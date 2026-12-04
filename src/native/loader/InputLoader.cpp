// InputLoader.cpp - builds input_di8.dll, the loader for EngineProtocol.
//
// The game loads its input plugin by name from its own folder:
//     LoadLibraryA("input_di8.dll"); GetProcAddress(module, "createIInput");
// and calls createIInput(engineKernel) once (hta.exe 0x0059EB40). This DLL takes that name.
// The game's real input plugin is renamed to input_di8_orig.dll; this loader forwards
// createIInput to it, so input works exactly as before. On that first call it also loads
// data\engine-protocol\engine-protocol.dll and calls its EngineProtocolInitialize, which loads
// the extensions (data\extensions\*.dll).
//
// If engine-protocol.dll is missing or refuses to start, the game runs normally without it.
// The loader's own log: data\engine-protocol\loader.log.
//
// The game frees this DLL in its exit routine (FreeLibrary, under the Windows loader lock).
// EngineProtocol stops its extensions earlier, on the game's thread ([hooks] application-exit),
// so DllMain does nothing: an extension's stop may wait for its own threads, which cannot end
// while the loader lock is held.

#include "EngineProtocolApi.h"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace
{
    // The game's plugin entry point: void* createIInput(void* engineKernel), cdecl.
    using CreateInputFunction = void* (*)(void* engineKernel);

    constexpr std::wstring_view OriginalInputLibraryName = L"input_di8_orig.dll";
    constexpr std::wstring_view EngineProtocolModuleName = L"engine-protocol.dll";  // in data\engine-protocol

    class InputLoader
    {
    public:
        InputLoader() = delete;

        // Runs on the first createIInput call: on the game's main thread, outside the
        // Windows loader lock (DllMain must not load other libraries).
        static bool PrepareOnFirstCall();
        static void* CreateInput(void* engineKernel) { return originalCreateInput(engineKernel); }

    private:
        static void LoadEngineProtocol();
        static void WriteLog(std::string_view message);
        // UTF-8: path::string() throws for a character outside the ANSI code page (a folder name).
        static std::string ToUtf8(const std::filesystem::path& path);
        static std::filesystem::path GetGameDirectory();

        template <typename FunctionType>
        static FunctionType GetExportedFunction(HMODULE module, const char* exportName)
        {
            // GetProcAddress returns a generic function pointer; convert it to the real type.
            return reinterpret_cast<FunctionType>(reinterpret_cast<void*>(GetProcAddress(module, exportName)));
        }

        static inline bool prepared = false;
        static inline CreateInputFunction originalCreateInput = nullptr;
        static inline std::ofstream logFile;
        static inline std::filesystem::path gameDirectory;
    };

    std::string InputLoader::ToUtf8(const std::filesystem::path& path)
    {
        const std::u8string text = path.u8string();
        return {text.begin(), text.end()};
    }

    std::filesystem::path InputLoader::GetGameDirectory()
    {
        // A path longer than the buffer comes back cut to its size: try again with a larger one.
        std::wstring executablePath(MAX_PATH, L'\0');
        DWORD length = 0;
        while ((length = GetModuleFileNameW(nullptr, executablePath.data(), static_cast<DWORD>(executablePath.size()))) ==
               executablePath.size())
        {
            executablePath.resize(executablePath.size() * 2);
        }
        executablePath.resize(length);
        return std::filesystem::path(executablePath).parent_path();
    }

    void InputLoader::WriteLog(std::string_view message)
    {
        if (logFile.is_open())
        {
            logFile << message << std::endl;
        }
    }

    void InputLoader::LoadEngineProtocol()
    {
        const std::filesystem::path modulePath = gameDirectory / "data" / "engine-protocol" / EngineProtocolModuleName;
        const HMODULE engineProtocolModule = LoadLibraryW(modulePath.c_str());
        if (engineProtocolModule == nullptr)
        {
            WriteLog("engine-protocol.dll not loaded (missing or failed): " + ToUtf8(modulePath));
            return;
        }

        const auto initialize =
            GetExportedFunction<EngineProtocolInitializeFunction>(engineProtocolModule, ENGINE_PROTOCOL_INITIALIZE_EXPORT);
        if (initialize == nullptr)
        {
            WriteLog("engine-protocol.dll does not export " ENGINE_PROTOCOL_INITIALIZE_EXPORT "; not used");
            return;
        }

        WriteLog(initialize() != 0 ? "engine-protocol.dll started"
                                   : "engine-protocol.dll did not start (see data\\engine-protocol\\engine-protocol.log)");
    }

    bool InputLoader::PrepareOnFirstCall()
    {
        if (prepared)
        {
            return originalCreateInput != nullptr;
        }
        prepared = true;

        gameDirectory = GetGameDirectory();
        const std::filesystem::path logDirectory = gameDirectory / "data" / "engine-protocol";
        std::error_code ignoredError;
        std::filesystem::create_directories(logDirectory, ignoredError);
        logFile.open(logDirectory / "loader.log", std::ios::out | std::ios::trunc);
        WriteLog("input_di8.dll EngineProtocol loader 1.0");

        const std::filesystem::path originalPath = gameDirectory / OriginalInputLibraryName;
        if (const HMODULE originalInputLibrary = LoadLibraryW(originalPath.c_str()); originalInputLibrary != nullptr)
        {
            originalCreateInput = GetExportedFunction<CreateInputFunction>(originalInputLibrary, "createIInput");
        }
        if (originalCreateInput == nullptr)
        {
            WriteLog("ERROR: cannot load the game's input plugin: " + ToUtf8(originalPath));
            MessageBoxW(nullptr,
                        L"The EngineProtocol loader could not load input_di8_orig.dll (the game's original "
                        L"input_di8.dll). Put it next to hta.exe.",
                        L"EngineProtocol loader", MB_OK | MB_ICONERROR);
            return false;
        }
        WriteLog("game input plugin loaded: " + ToUtf8(originalPath));

        LoadEngineProtocol();
        return true;
    }
}

// The single export the game looks up. The game finds it by its undecorated name and calls
// it with the C calling convention, so it has to be extern "C".
extern "C" __declspec(dllexport) void* createIInput(void* engineKernel)
{
    if (!InputLoader::PrepareOnFirstCall())
    {
        // The game uses the input object at once, without a check: it cannot run without one.
        ExitProcess(1);
    }
    return InputLoader::CreateInput(engineKernel);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, [[maybe_unused]] LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
