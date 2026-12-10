// ObjectXml.cpp

#include "engine/ObjectXml.h"

#include "protocol/Protocol.h"
#include "core/MemoryManager.h"
#include "truxx/Server/DynamicScene.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Base/ObjContainer.h"
#include "truxx/engine/cmn/XmlFile.h"
#include "truxx/engine/cmn/XmlNode.h"
#include "truxx/engine/ui/Wnd.h"
#include "engine/ObjContainerHooks.h"
#include "logging/Log.h"
#include "objects/EngineMemory.h"
#include "truxx/Server/Objects/Base/ObjChildNode.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <exception>
#include <utility>
#include <vector>

namespace
{
    constexpr std::size_t MaximumChildren = 64;  // an object's children walked at most
    constexpr std::int32_t ElementNode = 2;   // CreateNode's type of an element
    constexpr std::int32_t CursorNode = 0;    // ... of a node that points at one (FirstChild sets it)
    constexpr const char* ObjectElement = "Object";  // what the game's save names an object's node
    constexpr const char* WindowsElement = "GUI";    // ... the node of the windows' game data
    constexpr std::size_t StreamFunctions = 32;      // entries of the stand-in stream's function table

    // An XmlFile or XmlNode held as the game's ref_ptr holds one: AddRef when taken (a new one
    // comes with no reference), Release when let go.
    template <typename Xml>
    class XmlReference
    {
    public:
        explicit XmlReference(Xml* object) : object(object)
        {
            if (object != nullptr)
            {
                object->AddReference();
            }
        }
        ~XmlReference()
        {
            if (object != nullptr)
            {
                object->Release();
            }
        }
        XmlReference(const XmlReference&) = delete;
        XmlReference& operator=(const XmlReference&) = delete;

        Xml* Get() const { return object; }
        explicit operator bool() const { return object != nullptr; }

    private:
        Xml* object;
    };

    // The game's file stream as the XmlFile uses it: Size and Read (its Load reads the whole text,
    // then parses it) and Write (its Save prints every piece through it). The other entries of
    // the function table were not seen called: one stops the game with a log line rather than
    // run on with a broken stack.
    class MemoryStream
    {
    public:
        explicit MemoryStream(std::string text = {}) : functions(GetFunctions().data()), text(std::move(text)) {}

        const std::string& GetText() const { return text; }

    private:
        // int __thiscall Size()
        static std::int32_t __fastcall Size(const MemoryStream* self, std::uintptr_t)
        {
            return static_cast<std::int32_t>(self->text.size());
        }
        // int __thiscall Read(void* buffer, int size), ret 0x8
        static std::int32_t __fastcall Read(MemoryStream* self, std::uintptr_t, void* buffer, std::int32_t size)
        {
            const std::size_t count =
                std::min(self->text.size() - self->readPosition, static_cast<std::size_t>(std::max(size, 0)));
            std::memcpy(buffer, self->text.data() + self->readPosition, count);
            self->readPosition += count;
            return static_cast<std::int32_t>(count);
        }
        // void __thiscall Write(const void* buffer, int size), ret 0x8
        static void __fastcall Write(MemoryStream* self, std::uintptr_t, const char* buffer, std::int32_t size)
        {
            self->text.append(buffer, static_cast<std::size_t>(std::max(size, 0)));
        }
        template <std::size_t Index>
        static void __fastcall Unexpected(MemoryStream*, std::uintptr_t)
        {
            Log::Write("object xml: the game called its stream's function +0x{:X}, which EngineProtocol's stream does not "
                       "have - the game stops here",
                       Index * 4);
            std::terminate();
        }

        static const std::array<std::uintptr_t, StreamFunctions>& GetFunctions()
        {
            static const std::array<std::uintptr_t, StreamFunctions> functions = [] {
                std::array<std::uintptr_t, StreamFunctions> table{};
                [&]<std::size_t... Index>(std::index_sequence<Index...>) {
                    ((table[Index] = reinterpret_cast<std::uintptr_t>(&Unexpected<Index>)), ...);
                }(std::make_index_sequence<StreamFunctions>());
                const Protocol::ObjectXml& layout = Protocol::Get().objectXml;
                table[layout.streamSizeFunction / 4] = reinterpret_cast<std::uintptr_t>(&Size);
                table[layout.streamReadFunction / 4] = reinterpret_cast<std::uintptr_t>(&Read);
                table[layout.streamWriteFunction / 4] = reinterpret_cast<std::uintptr_t>(&Write);
                return table;
            }();
            return functions;
        }

        const std::uintptr_t* functions;  // first: what the game's code takes for the function table
        std::string text;
        std::size_t readPosition = 0;
    };

    // The stand-in stream's entries fit its function table.
    bool IsFileAvailable()
    {
        const Protocol::ObjectXml& layout = Protocol::Get().objectXml;
        const std::uint32_t streamFunctions[] = {layout.streamSizeFunction, layout.streamReadFunction,
                                                 layout.streamWriteFunction};
        return std::ranges::all_of(streamFunctions, [](std::uint32_t offset)
                                   { return offset != 0 && offset % 4 == 0 && offset / 4 < StreamFunctions; });
    }

    bool IsAvailable()
    {
        const Protocol::ObjectXml& layout = Protocol::Get().objectXml;
        return IsFileAvailable() && !layout.nameAttribute.empty();
    }

    hta::XmlFile* CreateXmlFile()
    {
        hta::MemoryManager* const core = hta::MemoryManager::Instance();
        return core != nullptr ? core->CreateXmlFile() : nullptr;
    }

    // node made a top element of the file's document, then the document's text; nothing when the
    // node did not go into the document (logged)
    std::optional<std::string> WriteText(hta::XmlFile* file, hta::XmlNode* node)
    {
        if (!file->AddRoot(node))
        {
            Log::Write("object xml: the node did not go into the document");
            return std::nullopt;
        }
        MemoryStream stream;
        file->Save(&stream);
        return stream.GetText();
    }

    // The file's document parsed from text; false when it is no XML the game reads (logged).
    bool ReadText(hta::XmlFile* file, std::string_view text)
    {
        MemoryStream stream{std::string(text)};
        if (!file->Load(&stream))
        {
            Log::Write("object xml: the text is no XML the game reads ({} bytes)", text.size());
            return false;
        }
        return true;
    }

    // cursor (a node CreateNode made with CursorNode) pointed at the document's first top element of
    // that name; false when there is none (logged).
    bool FindTopElement(hta::XmlFile* file, hta::XmlNode* cursor, const char* element)
    {
        if (cursor == nullptr || !file->FirstChild(cursor, element))
        {
            Log::Write("object xml: the text has no \"{}\" element", element);
            return false;
        }
        return true;
    }

    // One object finished as the game's Clone finishes the object it made from XML: its setup while
    // that is pending, its activation while that is (the not-saved byte cleared with it).
    void FinishOne(hta::Obj& object)
    {
        if (object.setupPending != 0)
        {
            object.Setup();
            object.setupPending = 0;
        }
        if (object.activationPending != 0)
        {
            object.Activate();
            object.activationPending = 0;
            object.notSaved = 0;
        }
    }

    // The new object and every object under it, at every depth, as the game's Clone finishes them:
    // a child's own children were made by the same load (a barricade's team and the car in it), and
    // a vehicle not finished has no setup components (its velocity without physics, [objects]
    // object-setup-function).
    void Finish(std::uintptr_t object, int depth = 0)
    {
        constexpr int MaximumDepth = 8;
        hta::Obj& finished = *hta::Obj::At(object);
        FinishOne(finished);
        if (depth >= MaximumDepth)
        {
            return;
        }
        std::vector<std::uintptr_t> children;
        hta::ForEachObject(finished.children, MaximumChildren, [&](std::uintptr_t child) { children.push_back(child); });
        for (const std::uintptr_t child : children)
        {
            Finish(child, depth + 1);
        }
    }

    // The saved flags as the game's save clears them on every object before it writes one: an
    // object still marked saved is "already saved to XML", a critical error.
    void ClearSavedFlags()
    {
        for (const std::int32_t id : Engine::ObjContainerHooks::GetAllObjectIds())
        {
            if (const std::uintptr_t object = Engine::ObjContainerHooks::FindObject(id); object != 0)
            {
                hta::Obj::At(object)->saved = 0;
            }
        }
    }
}

namespace Engine
{
    std::optional<std::string> ObjectXml::Save(std::uintptr_t object)
    {
        if (object == 0 || !IsAvailable())
        {
            Log::Write("object xml: {}", object == 0 ? "no object to save" : "not available in this game build");
            return std::nullopt;
        }
        const XmlReference file(CreateXmlFile());
        const XmlReference node(file ? file.Get()->CreateNode(ElementNode, ObjectElement) : nullptr);
        if (!node)
        {
            Log::Write("object xml: the game made no XML file or node");
            return std::nullopt;
        }
        // in save mode 0, as Obj::Clone writes its copy: a game's save in progress has 1, in which the objects also
        // write their ids, and a load as saved would give the new objects those ids
        hta::ObjContainer* const objects = hta::ObjContainer::Instance();
        const std::int32_t saveMode = objects->saveMode;
        objects->saveMode = 0;
        ClearSavedFlags();
        hta::Obj::At(object)->SaveToXml(file.Get(), node.Get());
        objects->saveMode = saveMode;
        return WriteText(file.Get(), node.Get());
    }

    std::optional<std::string> ObjectXml::SaveWindow(std::uintptr_t window)
    {
        if (window == 0 || !IsFileAvailable())
        {
            Log::Write("window xml: {}", window == 0 ? "no window to save" : "not available in this game build");
            return std::nullopt;
        }
        const XmlReference file(CreateXmlFile());
        const XmlReference parent(file ? file.Get()->CreateNode(ElementNode, WindowsElement) : nullptr);
        if (!parent)
        {
            Log::Write("window xml: the game made no XML file or node");
            return std::nullopt;
        }
        if (!hta::Wnd::At(window)->GameDataSave(file.Get(), parent.Get()))
        {
            Log::Write("window xml: the window wrote no game data (not inited?)");
            return std::nullopt;
        }
        return WriteText(file.Get(), parent.Get());
    }

    bool ObjectXml::LoadWindow(std::uintptr_t window, std::string_view text)
    {
        if (window == 0 || !IsFileAvailable())
        {
            Log::Write("window xml: {}", window == 0 ? "no window to load" : "not available in this game build");
            return false;
        }
        const XmlReference file(CreateXmlFile());
        if (!file || !ReadText(file.Get(), text))
        {
            return false;
        }
        const XmlReference cursor(file.Get()->CreateNode(CursorNode, nullptr));
        if (!FindTopElement(file.Get(), cursor.Get(), WindowsElement))
        {
            return false;
        }
        if (!hta::Wnd::At(window)->GameDataLoad(file.Get(), cursor.Get()))
        {
            Log::Write("window xml: the window read its game data with errors (the game's log says which)");
            return false;
        }
        return true;
    }

    std::int32_t ObjectXml::Load(std::string_view text, const char* name, bool asSaved)
    {
        if (!IsAvailable())
        {
            Log::Write("object xml: not available in this game build");
            return -1;
        }
        const XmlReference file(CreateXmlFile());
        if (!file)
        {
            Log::Write("object xml: the game made no XML file");
            return -1;
        }
        if (!ReadText(file.Get(), text))
        {
            return -1;
        }
        const XmlReference cursor(file.Get()->CreateNode(CursorNode, nullptr));
        if (!FindTopElement(file.Get(), cursor.Get(), ObjectElement))
        {
            return -1;
        }
        if (name != nullptr)
        {
            cursor.Get()->SetAttribute(Protocol::Get().objectXml.nameAttribute.c_str(), name);
        }
        hta::DynamicScene* const scene = hta::DynamicScene::Instance();
        if (scene == nullptr)
        {
            Log::Write("object xml: no dynamic scene (no level)");
            return -1;
        }
        // a save's load (the level's, 0x0060CDE0) loads its objects in save mode 1 with the saved objects' load count
        // raised, and finishes them before the mode goes back
        hta::ObjContainer* const objects = hta::ObjContainer::Instance();
        const std::int32_t saveMode = objects->saveMode;
        if (asSaved)
        {
            objects->saveMode = 1;
            objects->BeginSavedObjectsLoad();
        }
        // an empty std::vector<int> of classes (all zero): any class
        const std::array<std::uintptr_t, 4> anyClass{};
        const std::int32_t objectId = scene->LoadObject(file.Get(), cursor.Get(), anyClass.data());
        if (asSaved)
        {
            objects->EndSavedObjectsLoad();
        }
        const std::uintptr_t object = objectId >= 0 ? ObjContainerHooks::FindObject(objectId) : 0;
        if (object != 0)
        {
            Finish(object);
        }
        objects->saveMode = saveMode;
        if (object == 0)
        {
            Log::Write("object xml: the game made no object of the text");
            return -1;
        }
        return objectId;
    }
}
