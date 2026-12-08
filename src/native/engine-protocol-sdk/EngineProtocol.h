// EngineProtocol.h - the C++ side of an EngineProtocol extension.
//
// An extension is one class derived from EngineExtension, named by the macro in one .cpp file:
//
//     class MyExtension : public EngineExtension
//     {
//     public:
//         bool Start() override
//         {
//             Register(std::make_unique<GameWindowCursor>());  // an optional tool
//             RegisterToolsTab(std::make_unique<MyToolsTab>()); // its page in the game's Options
//             listener.emplace();                               // an EngineListener of its own
//             return true;
//         }
//
//     private:
//         std::optional<MyWorldListener> listener;
//     };
//
//     ENGINE_PROTOCOL_EXTENSION(MyExtension, "my-extension", "1.0.0")
//
// Before Start, the extension's log (Log::Write) is open, a new file every run:
// data\extensions\<name>\logs\<name>_<date>_<time>.log, or the folder and name the extension class's own static
// GetLogPlace gives (see EngineExtension::GetLogPlace). The game's Lua is bound and attached
// (LuaScript). The files of data\extensions\<name>\override replace the game's at the same path
// under data\ (GameDataOverrideSystem).
// Stop() runs before the extension is unloaded; the tools are stopped after it, then the
// extension object is destroyed (its listeners with it).

#pragma once

#include "EngineProtocolApi.h"
#include "settings/ExtensionToolsTab.h"
#include "tools/EngineTool.h"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// What every extension (and engine-protocol.dll itself) knows about the running engine.
class EngineProtocol
{
public:
    EngineProtocol() = delete;

    // Remembers the API table (engine-protocol.dll binds its own) and binds the game's Lua.
    static void Bind(const EngineProtocolApi* api, EngineProtocolExtension* self);
    static bool IsBound() { return api != nullptr; }

    static const EngineProtocolApi& GetApi() { return *api; }
    static EngineProtocolExtension* GetSelf() { return self; }

    // Field offsets of the running game build; a copy, so reading one is a single load.
    static const EngineProtocolLayouts& GetLayouts() { return layouts; }

    static const std::filesystem::path& GetGameDirectory() { return gameDirectory; }

    // data\extensions\<name> (empty in engine-protocol.dll itself).
    static const std::filesystem::path& GetDataDirectory() { return dataDirectory; }
    static std::string_view GetExtensionName();

private:
    static inline const EngineProtocolApi* api = nullptr;
    static inline EngineProtocolExtension* self = nullptr;
    static inline EngineProtocolLayouts layouts{};
    static inline std::filesystem::path gameDirectory;
    static inline std::filesystem::path dataDirectory;
};

class EngineExtension
{
public:
    EngineExtension() = default;
    EngineExtension(const EngineExtension&) = delete;
    EngineExtension& operator=(const EngineExtension&) = delete;
    virtual ~EngineExtension() = default;

    // Registers listeners and tools. False: the extension does not run (it is unloaded).
    virtual bool Start() = 0;
    virtual void Stop() {}

    // Where the extension's log goes: its folder under data\extensions\<name>\logs (empty: that folder itself) and its
    // file's name before _<date>_<time>.log (empty: the extension's name). An extension class chooses them with a
    // public static GetLogPlace of its own, which hides this one; it runs before the class is made, as the log opens
    // first.
    struct LogPlace
    {
        std::filesystem::path folder;
        std::string baseName;
    };
    static LogPlace GetLogPlace() { return {}; }

    // Called by the exports ENGINE_PROTOCOL_EXTENSION writes.
    using Factory = EngineExtension* (*)();
    static std::int32_t StartInstance(const EngineProtocolApi* api, EngineProtocolExtension* self, Factory factory,
                                      const char* version, const LogPlace& logPlace);
    static void StopInstance();

protected:
    // Starts an optional tool (GameWindowCursor, FramePacing, ImGuiProvider or a subclass that
    // overrides it) and keeps it until the extension stops. Null when another extension owns a
    // tool of that name already or it cannot start (both logged).
    template <typename Tool>
    Tool* Register(std::unique_ptr<Tool> tool)
    {
        return static_cast<Tool*>(RegisterTool(std::move(tool)));
    }

    // Puts the extension's settings and keys into the game's Options ("Extensions" tab; see
    // ExtensionToolsTab) and keeps the tab until the extension stops. One per extension; null
    // when it cannot be added (logged).
    template <typename Tab>
    Tab* RegisterToolsTab(std::unique_ptr<Tab> tab)
    {
        return static_cast<Tab*>(RegisterTab(std::move(tab)));
    }

private:
    EngineTool* RegisterTool(std::unique_ptr<EngineTool> tool);
    ExtensionToolsTab* RegisterTab(std::unique_ptr<ExtensionToolsTab> tab);
    void StopTools();

    std::vector<std::unique_ptr<EngineTool>> tools;
    std::unique_ptr<ExtensionToolsTab> toolsTab;
};

#define ENGINE_PROTOCOL_EXTENSION(ExtensionClass, extensionName, extensionVersion)                                     \
    extern "C" __declspec(dllexport) const EngineProtocolExtensionInfo* ENGINE_PROTOCOL_CALL                              \
    EngineProtocolExtensionGetInfo()                                                                                      \
    {                                                                                                                     \
        static const EngineProtocolExtensionInfo info{sizeof(EngineProtocolExtensionInfo),                                \
                                                      ENGINE_PROTOCOL_API_VERSION_MAJOR,                                  \
                                                      ENGINE_PROTOCOL_API_VERSION_MINOR, extensionName, extensionVersion}; \
        return &info;                                                                                                     \
    }                                                                                                                     \
    extern "C" __declspec(dllexport) std::int32_t ENGINE_PROTOCOL_CALL EngineProtocolExtensionStart(                      \
        const EngineProtocolApi* api, EngineProtocolExtension* self)                                                      \
    {                                                                                                                     \
        return EngineExtension::StartInstance(                                                                            \
            api, self, []() -> EngineExtension* { return new ExtensionClass(); }, extensionVersion,                      \
            ExtensionClass::GetLogPlace());                                                                               \
    }                                                                                                                     \
    extern "C" __declspec(dllexport) void ENGINE_PROTOCOL_CALL EngineProtocolExtensionStop()                              \
    {                                                                                                                     \
        EngineExtension::StopInstance();                                                                                  \
    }
