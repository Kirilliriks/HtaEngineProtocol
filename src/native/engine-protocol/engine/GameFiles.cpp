// GameFiles.cpp

#include "engine/GameFiles.h"

#include "protocol/Protocol.h"
#include "memory/CodePatcher.h"

#include <windows.h>

#include <mutex>
#include <unordered_map>

namespace Engine
{
    namespace
    {
        std::mutex redirectsMutex;
        std::unordered_map<std::string, std::string> redirects;  // by NormalizeName

        // "Data/IF\ico/x.dds" and "data\if\ico\x.dds" are one file.
        std::string NormalizeName(std::string_view name)
        {
            std::string normalized;
            normalized.reserve(name.size());
            for (const char character : name)
            {
                const char next = character == '/' ? '\\' : character;
                if (next == '\\' && (normalized.empty() || normalized.back() == '\\'))
                {
                    continue;
                }
                normalized.push_back(next >= 'A' && next <= 'Z' ? static_cast<char>(next - 'A' + 'a') : next);
            }
            while (normalized.starts_with(".\\"))
            {
                normalized.erase(0, 2);
            }
            return normalized;
        }
    }

    std::string GameFiles::GetRedirect(std::string_view name)
    {
        const std::lock_guard lock(redirectsMutex);
        if (redirects.empty())
        {
            return {};
        }
        const auto found = redirects.find(NormalizeName(name));
        return found != redirects.end() ? found->second : std::string();
    }

    bool GameFiles::RedirectFile(std::string_view name, std::string_view replacement, std::string& errorMessage)
    {
        if (originalOpenFile == nullptr &&
            !CodePatcher::Install(Protocol::Get().hooks.openFile, &OpenFile, originalOpenFile, errorMessage))
        {
            return false;
        }
        const std::string key = NormalizeName(name);
        const std::lock_guard lock(redirectsMutex);
        if (replacement.empty())
        {
            redirects.erase(key);
        }
        else
        {
            redirects[key] = std::string(replacement);
        }
        return true;
    }

    bool GameFiles::OpenNewFilesFromDisk(std::string& errorMessage)
    {
        if (originalOpenFile == nullptr &&
            !CodePatcher::Install(Protocol::Get().hooks.openFile, &OpenFile, originalOpenFile, errorMessage))
        {
            return false;
        }
        newFilesFromDisk = true;
        return true;
    }

    int __fastcall GameFiles::OpenFile(std::uintptr_t fileSystem, std::uintptr_t unused, std::uintptr_t stream,
                                       const char* name, int mode)
    {
        const bool reading = name != nullptr && mode == static_cast<int>(Protocol::Get().files.readMode);
        if (reading)
        {
            const std::string replacement = GetRedirect(name);
            if (!replacement.empty() && (originalOpenFile(fileSystem, unused, stream, replacement.c_str(), mode) & 0xFF) != 0)
            {
                return 1;
            }
        }
        const int opened = originalOpenFile(fileSystem, unused, stream, name, mode);
        if ((opened & 0xFF) != 0 || !reading || !newFilesFromDisk || (name[0] != '\0' && name[1] == ':'))
        {
            return opened;
        }
        // not in the start's index: a file written since by another process, opened by its full
        // path (a name with a drive is a disk file to OpenFile); the engine's relative names count
        // from the game's working folder. The ANSI functions, as the engine's names are ANSI: a
        // folder they cannot name gives a path that is not found, never an exception in this hook.
        char fullName[MAX_PATH];
        const DWORD length = GetFullPathNameA(name, MAX_PATH, fullName, nullptr);
        const DWORD attributes = length != 0 && length < MAX_PATH ? GetFileAttributesA(fullName) : INVALID_FILE_ATTRIBUTES;
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            return opened;
        }
        return originalOpenFile(fileSystem, unused, stream, fullName, mode);
    }
}
