// ExtensionLoader.cpp

#include "extensions/ExtensionLoader.h"

#include "engine/OptionsWindow.h"
#include "extensions/EventDispatcher.h"
#include "extensions/SettingsRegistry.h"
#include "extensions/ToolRegistry.h"
#include "logging/Log.h"

#include <cstddef>
#include <algorithm>
#include <memory>
#include <string_view>
#include <vector>

namespace
{
    // Started, in load order.
    std::vector<std::unique_ptr<EngineProtocolExtension>> extensions;

    template <typename Function>
    Function GetExport(HMODULE module, const char* exportName)
    {
        return reinterpret_cast<Function>(reinterpret_cast<void*>(GetProcAddress(module, exportName)));
    }

    // For the log: path::string() throws for a character outside the ANSI code page.
    std::string ToUtf8(const std::filesystem::path& path)
    {
        const std::u8string text = path.u8string();
        return {text.begin(), text.end()};
    }

    // Also a folder name.
    bool IsValidName(std::string_view name)
    {
        return !name.empty() && name.size() <= 64 && std::ranges::all_of(name, [](char character) {
            return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                   (character >= '0' && character <= '9') || character == '-' || character == '_';
        });
    }

    bool IsLoaded(std::string_view name)
    {
        return std::ranges::any_of(extensions, [name](const auto& extension) { return extension->name == name; });
    }

    // Checks the DLL's exports and versions; the extension (not started yet), or nothing (logged).
    std::unique_ptr<EngineProtocolExtension> Inspect(HMODULE module, const std::string& fileName,
                                                     const std::filesystem::path& extensionsDirectory)
    {
        const auto getInfo =
            GetExport<EngineProtocolExtensionGetInfoFunction>(module, ENGINE_PROTOCOL_EXTENSION_GET_INFO_EXPORT);
        const auto stop = GetExport<EngineProtocolExtensionStopFunction>(module, ENGINE_PROTOCOL_EXTENSION_STOP_EXPORT);
        const EngineProtocolExtensionInfo* const info = getInfo != nullptr ? getInfo() : nullptr;
        if (info == nullptr || stop == nullptr ||
            GetProcAddress(module, ENGINE_PROTOCOL_EXTENSION_START_EXPORT) == nullptr ||
            info->size < offsetof(EngineProtocolExtensionInfo, version) + sizeof(info->version))
        {
            Log::Write("{}: not an EngineProtocol extension (missing exports), skipped", fileName);
            return nullptr;
        }
        const std::string name = info->name != nullptr ? info->name : "";
        const std::string version = info->version != nullptr ? info->version : "?";
        if (!IsValidName(name))
        {
            Log::Write("{}: invalid extension name '{}' (letters, digits, '-', '_'), skipped", fileName, name);
            return nullptr;
        }
        if (info->apiVersionMajor != ENGINE_PROTOCOL_API_VERSION_MAJOR ||
            info->apiVersionMinor > ENGINE_PROTOCOL_API_VERSION_MINOR)
        {
            Log::Write("{} {} ({}): built for API {}.{}, this EngineProtocol has {}.{}; skipped", name, version, fileName,
                       info->apiVersionMajor, info->apiVersionMinor, ENGINE_PROTOCOL_API_VERSION_MAJOR,
                       ENGINE_PROTOCOL_API_VERSION_MINOR);
            return nullptr;
        }
        if (IsLoaded(name))
        {
            Log::Write("{} ({}): an extension with that name is loaded already, skipped", name, fileName);
            return nullptr;
        }
        const std::filesystem::path dataDirectory = extensionsDirectory / name;
        std::error_code ignoredError;
        std::filesystem::create_directories(dataDirectory, ignoredError);
        return std::make_unique<EngineProtocolExtension>(
            EngineProtocolExtension{name, version, dataDirectory.wstring(), module, stop});
    }
}

void ExtensionLoader::LoadAll(const std::filesystem::path& extensionsDirectory, const EngineProtocolApi& api)
{
    std::error_code directoryError;
    std::filesystem::create_directories(extensionsDirectory, directoryError);
    std::vector<std::filesystem::path> files;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(extensionsDirectory, directoryError))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".dll")
        {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    if (files.empty())
    {
        Log::Write("no extensions in {}", ToUtf8(extensionsDirectory));
        return;
    }

    for (const std::filesystem::path& file : files)
    {
        const std::string fileName = ToUtf8(file.filename());
        // its own dependencies are looked for next to it first
        const HMODULE module = LoadLibraryExW(file.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (module == nullptr)
        {
            Log::Write("{}: not loaded (Windows error {})", fileName, GetLastError());
            continue;
        }
        std::unique_ptr<EngineProtocolExtension> extension = Inspect(module, fileName, extensionsDirectory);
        if (!extension)
        {
            FreeLibrary(module);
            continue;
        }
        const auto start =
            GetExport<EngineProtocolExtensionStartFunction>(module, ENGINE_PROTOCOL_EXTENSION_START_EXPORT);
        if (start(&api, extension.get()) == 0)
        {
            // It may have patched engine functions for its listeners, and a hook on another thread
            // may still walk a listener list it was in: it stays loaded, without listeners.
            EventDispatcher::RemoveAllOf(extension.get());
            ToolRegistry::ReleaseAllOf(extension.get());
            Engine::OptionsWindow::Forget(extension.get());
            SettingsRegistry::RemoveAllOf(extension.get());
            Log::Write("{} {}: did NOT start (see its log in data\\extensions\\{}\\logs)", extension->name,
                       extension->version, extension->name);
            extension.release();  // the DLL may still hold the pointer
            continue;
        }
        Log::Write("{} {} started ({})", extension->name, extension->version, fileName);
        extensions.push_back(std::move(extension));
    }
}

std::size_t ExtensionLoader::GetCount()
{
    return extensions.size();
}

void ExtensionLoader::StopAll()
{
    for (auto extension = extensions.rbegin(); extension != extensions.rend(); ++extension)
    {
        (*extension)->stop();
        EventDispatcher::RemoveAllOf(extension->get());
        ToolRegistry::ReleaseAllOf(extension->get());
        Engine::OptionsWindow::Forget(extension->get());
        SettingsRegistry::RemoveAllOf(extension->get());
        Log::Write("{} stopped", (*extension)->name);
    }
    // the modules stay loaded: the process is ending, and hooks may still run on other threads
    extensions.clear();
}
