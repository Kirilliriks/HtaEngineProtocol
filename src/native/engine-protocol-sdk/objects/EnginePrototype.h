// EnginePrototype.h
//
// The engine's object prototypes (data\gamedata\gameobjects\*.xml), by the prototype id
// CreateNewObject takes: e.g. whether an object about to be created is a vehicle. An id is a place in
// the game's list (the order of data\gamedata\gameobjects), so it means another prototype in a build
// with other data files; a name, compared exactly, means the same one.

#pragma once

#include "truxx/Server/Objects/Base/PrototypeInfo.h"
#include "EngineProtocol.h"
#include "objects/EngineClass.h"

#include "objects/EngineMemory.h"

#include <cstdint>
#include <string>
#include <string_view>

class EnginePrototype
{
public:
    EnginePrototype() = delete;

    // The class of the objects the prototype creates; not valid for an unknown id.
    static EngineClass GetClass(int prototypeId)
    {
        return EngineClass(
            reinterpret_cast<std::uintptr_t>(EngineProtocol::GetApi().GetPrototypeClass(prototypeId)));
    }

    static bool IsKindOf(int prototypeId, const EngineClassName& className)
    {
        return GetClass(prototypeId).IsKindOf(className);
    }

    // Its name (what CreateNewObject's prototypeName and the Lua methods take, e.g. "someChest");
    // empty for an unknown id.
    static std::string_view GetName(int prototypeId)
    {
        const auto prototype = reinterpret_cast<std::uintptr_t>(EngineProtocol::GetApi().GetPrototype(prototypeId));
        if (prototype == 0)
        {
            return {};
        }
        return EngineMemory::ReadText(
            reinterpret_cast<std::uintptr_t>(hta::PrototypeInfo::At(prototype)->name),
            MaximumNameLength);
    }

    // The number of prototypes: their ids are 0 .. count - 1 (the first id without a name ends them).
    static int GetCount()
    {
        int count = 0;
        while (!GetName(count).empty())
        {
            ++count;
        }
        return count;
    }

    // The prototype of that name (-1: none or an empty name): the game builds number their prototypes apart, so a
    // name is what goes between them.
    static int FindByName(std::string_view name)
    {
        for (int prototypeId = 0; !name.empty(); ++prototypeId)
        {
            const std::string_view found = GetName(prototypeId);
            if (found.empty())
            {
                break;
            }
            if (found == name)
            {
                return prototypeId;
            }
        }
        return -1;
    }

    // Marked "Abstract" in its XML: a base other prototypes copy, never an object of its own (?).
    static bool IsAbstract(int prototypeId) { return EngineProtocol::GetApi().IsPrototypeAbstract(prototypeId) != 0; }

    // Its "ParentPrototype" (empty: none, or an unknown id).
    static std::string GetParentName(int prototypeId) { return ReadText(EngineProtocol::GetApi().GetPrototypeParentName, prototypeId); }
    // The name of its resource type (data\gamedata\resourcetypes.xml, e.g. "SMALL_GUN", "GADGET_WEAPON").
    static std::string GetResourceTypeName(int prototypeId)
    {
        return ReadText(EngineProtocol::GetApi().GetPrototypeResourceTypeName, prototypeId);
    }

    static constexpr std::size_t MaximumNameLength = 127;

private:
    using TextFunction = std::int32_t(ENGINE_PROTOCOL_CALL*)(std::int32_t prototypeId, char* buffer, std::int32_t capacity);
    static std::string ReadText(TextFunction function, int prototypeId)
    {
        char buffer[MaximumNameLength + 1] = {};
        const std::int32_t length = function(prototypeId, buffer, static_cast<std::int32_t>(sizeof(buffer)));
        return length > 0 && length < static_cast<std::int32_t>(sizeof(buffer)) ? std::string(buffer, static_cast<std::size_t>(length))
                                                                                : std::string();
    }
};
