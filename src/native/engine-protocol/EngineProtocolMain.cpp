// EngineProtocolMain.cpp - the exports of engine-protocol.dll for the loader (input_di8.dll).
//
// EngineProtocolInitialize, once while the game loads its input plugin (main thread):
//  1. its log, a new one every run: data\engine-protocol\logs\engine-protocol_<date>_<time>.log;
//  2. the engine data of the running hta.exe (data\engine-protocol\engine\*.toml);
//  3. the API table, bound here too (the SDK's objects and Lua code serve EngineProtocol itself);
//  4. the game's Lua state (created once while hta.exe starts, before it loads the input plugin);
//  5. the extensions in data\extensions.
// Engine functions are patched later, when the first listener of their event is added; Server::Init at once, as
// every level's load logs the address space (AddressSpaceLog), with or without extensions.
//
// Shutdown, on the game's thread as its exit routine starts ([hooks] application-exit): the
// extensions stop (in reverse order), the patches are removed. Not in a DllMain: the game frees
// its input plugin, the loader, later in that routine, under the Windows loader lock, where an
// extension's stop could not wait for its own threads to end.

#include "EngineProtocol.h"
#include "tools/PathText.h"
#include "protocol/Protocol.h"
#include "engine/ApplicationHooks.h"
#include "engine/NpcTalk.h"
#include "engine/Renderer.h"
#include "engine/RepositoryHooks.h"
#include "engine/ServerHooks.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PhysicsIslands.h"
#include "engine/VehiclePartLoss.h"
#include "engine/Texts.h"
#include "extensions/ApiTable.h"
#include "extensions/EventDispatcher.h"
#include "extensions/ExtensionLoader.h"
#include "logging/Log.h"
#include "lua/LuaScript.h"
#include "memory/CodePatcher.h"

#ifdef ENGINE_PROTOCOL_DEBUG
#include "engine/debug/FrameStallSampler.h"
#include "engine/debug/LandscapeCellCheck.h"
#include "engine/debug/MethodCallCheck.h"
#endif

#include <windows.h>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace
{
#ifdef ENGINE_PROTOCOL_DEBUG
#define ENGINE_PROTOCOL_VERSION_NUMBER "1.3.0-debug"
#else
#define ENGINE_PROTOCOL_VERSION_NUMBER "1.3.0"
#endif
    constexpr std::string_view VersionNumber = ENGINE_PROTOCOL_VERSION_NUMBER;
    constexpr std::string_view Version = ENGINE_PROTOCOL_VERSION_NUMBER " (" ENGINE_PROTOCOL_NOTES_VERSION ")";

    std::optional<Protocol> gameData;
    bool running = false;

    using ApplicationExitFunction = void(__fastcall*)(void* application, void* unusedEdx);
    ApplicationExitFunction originalApplicationExit = nullptr;

    std::filesystem::path GetGameDirectory()
    {
        // A path longer than the buffer comes back cut to its size: try again with a larger one.
        std::wstring executablePath(MAX_PATH, L'\0');
        DWORD length = 0;
        while ((length = GetModuleFileNameW(nullptr, executablePath.data(),
                                            static_cast<DWORD>(executablePath.size()))) == executablePath.size())
        {
            executablePath.resize(executablePath.size() * 2);
        }
        executablePath.resize(length);
        return std::filesystem::path(executablePath).parent_path();
    }

    void Shutdown()
    {
        if (!running)
        {
            return;
        }
        running = false;
        ExtensionLoader::StopAll();
        // The trampolines stay, so the original of this very hook is still called below.
        CodePatcher::RemoveAll();
        Log::Write("EngineProtocol stopped");
        Log::Close();
    }

    void __fastcall ApplicationExitHook(void* application, void* unusedEdx)
    {
        Shutdown();
        originalApplicationExit(application, unusedEdx);
    }

    bool Initialize()
    {
        const std::filesystem::path gameDirectory = GetGameDirectory();
        const std::filesystem::path dataDirectory = gameDirectory / "data" / "engine-protocol";
        Log::Open(dataDirectory / "logs", "engine-protocol");
        Log::Write("EngineProtocol {} starting (API {}.{})", Version, ENGINE_PROTOCOL_API_VERSION_MAJOR,
                   ENGINE_PROTOCOL_API_VERSION_MINOR);

        std::string errorMessage;
        gameData = Protocol::ReadForRunningGame(dataDirectory / "engine", errorMessage);
        if (!gameData)
        {
            Log::Write("EngineProtocol disabled, this game build is not known: {}", errorMessage);
            return false;
        }
        Protocol::SetCurrent(&*gameData);
        Log::Write("engine: {} ({})", gameData->name, PathText(gameData->sourceFile.filename()));
        for (const std::string& other : gameData->alsoMatching)
        {
            Log::Write("engine: {} matches this executable too: their code signatures do not tell the builds apart",
                       other);
        }
        if (!gameData->renderer)
        {
            Log::Write("renderer events not available: {}", gameData->rendererProblem);
        }
        if (!gameData->input)
        {
            Log::Write("mouse input event not available: {}", gameData->inputProblem);
        }

        const EngineProtocolApi& api = ApiTable::Build(*gameData, Version, gameDirectory);
        EngineProtocol::Bind(&api, nullptr);
        if (!LuaScript::Attach())
        {
            Log::Write("EngineProtocol disabled: the game's Lua interpreter does not exist yet");
            return false;
        }
        // before the interface loads its dialogs
        if (!Engine::Renderer::InstallRenderTextureReferences(errorMessage))
        {
            Log::Write("model windows of one size may lose their picture when others of that size go: {}", errorMessage);
        }
        if (!Engine::NpcTalk::InstallReplyFiles(errorMessage))
        {
            Log::Write("the towns' jobs' replies NOT told apart: {}", errorMessage);
        }
        if (!Engine::RepositoryHooks::InstallItemCleanup(errorMessage))
        {
            Log::Write("the items of removed trucks' trunks NOT removed with them: {}", errorMessage);
        }
        if (!Engine::ServerHooks::Install(errorMessage))
        {
            Log::Write("the address space NOT logged at a level's load: {}", errorMessage);
        }
        if (!Engine::VehiclePartLoss::InstallProcessModifier(errorMessage))
        {
            Log::Write("a vehicle without its CHASSIS part is NOT guarded: its health or fuel change crashes the game: {}",
                       errorMessage);
        }
        if (!Engine::ObjContainerHooks::InstallRemoval(errorMessage))
        {
            Log::Write("an item view showing a deleted gun or part is NOT cleared: its next draw crashes the game: {}",
                       errorMessage);
        }
        if (!Engine::ServerHooks::InstallPhysicsStep(errorMessage))
        {
            Log::Write("a level's pieces are NOT settled at its load: a save holding a pile of them overflows the "
                       "physics solver's stack: {}", errorMessage);
        }
        if (!Engine::PhysicsIslands::InstallStackGuard(errorMessage))
        {
            Log::Write("a pile of bodies too big for the physics solver's stack is NOT guarded: it crashes the game: {}",
                       errorMessage);
        }
#ifdef ENGINE_PROTOCOL_DEBUG
        if (!Engine::MethodCallCheck::Install(errorMessage))
        {
            Log::Write("bad object method calls NOT logged: {}", errorMessage);
        }
        if (!Engine::LandscapeCellCheck::Install(errorMessage))
        {
            Log::Write("landscape cells woken around pieces NOT logged: {}", errorMessage);
        }
        if (!Engine::FrameStallSampler::Start(errorMessage))
        {
            Log::Write("frame stalls NOT sampled: {}", errorMessage);
        }
#endif
        // EngineProtocol's own ids (the Options' Extensions tab, the main menu's version line)
        Engine::Texts::AddExtensionTexts(gameDirectory, "data\\engine-protocol\\text", "");
        ExtensionLoader::LoadAll(gameDirectory / "data" / "extensions", api);
        if (!Engine::ApplicationHooks::InstallVersionLine(VersionNumber, ExtensionLoader::GetCount(), errorMessage))
        {
            Log::Write("the main menu's version line NOT extended: {}", errorMessage);
        }
        if (!CodePatcher::Install(gameData->hooks.applicationExit, &ApplicationExitHook, originalApplicationExit,
                                  errorMessage))
        {
            Log::Write("the extensions are NOT stopped when the game ends: {}", errorMessage);
        }
        return true;
    }
}

extern "C" __declspec(dllexport) std::int32_t ENGINE_PROTOCOL_CALL EngineProtocolInitialize()
{
    if (running)
    {
        return 1;
    }
    running = Initialize();
    return running ? 1 : 0;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, [[maybe_unused]] LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
