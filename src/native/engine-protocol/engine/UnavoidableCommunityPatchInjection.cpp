// UnavoidableCommunityPatchInjection.cpp

#include "engine/UnavoidableCommunityPatchInjection.h"

#include "memory/CodePatcher.h"
#include "protocol/Protocol.h"
#include "logging/Log.h"

#include <windows.h>

#include <array>
#include <filesystem>
#include <span>
#include <string>
#include <utility>

namespace Engine
{
    namespace
    {
        std::wstring Lowercase(std::wstring text)
        {
            CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
            return text;
        }

        // The full path of a disk file's handle, lowercase, without the \\?\ prefix; empty for
        // anything else.
        std::wstring GetFilePath(HANDLE handle)
        {
            if (GetFileType(handle) != FILE_TYPE_DISK)
            {
                return {};
            }
            std::array<wchar_t, MAX_PATH * 2> buffer{};
            const DWORD length = GetFinalPathNameByHandleW(handle, buffer.data(), static_cast<DWORD>(buffer.size()),
                                                           FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
            if (length == 0 || length >= buffer.size())
            {
                return {};
            }
            std::wstring path(buffer.data(), length);
            if (path.starts_with(L"\\\\?\\"))
            {
                path.erase(0, 4);
            }
            return Lowercase(path);
        }

        // The full path of a file name in the working directory, as GetFilePath gives it.
        std::wstring GetWorkingPath(const std::wstring& name)
        {
            std::array<wchar_t, MAX_PATH * 2> directory{};
            const DWORD length = GetCurrentDirectoryW(static_cast<DWORD>(directory.size()), directory.data());
            if (length == 0 || length >= directory.size())
            {
                return {};
            }
            std::array<wchar_t, MAX_PATH * 2> longDirectory{};
            const DWORD longLength =
                GetLongPathNameW(directory.data(), longDirectory.data(), static_cast<DWORD>(longDirectory.size()));
            const std::filesystem::path full =
                std::filesystem::path(longLength != 0 && longLength < longDirectory.size() ? longDirectory.data()
                                                                                           : directory.data()) /
                name;
            return Lowercase(full.lexically_normal().wstring());
        }

        // The log's text so far, from the released file into the new one through its handle (whose
        // position then is after it: library.dll writes on behind it), the released file left empty
        // for the next game. False when it cannot be read or written.
        bool MoveLogText(const std::wstring& path, HANDLE client)
        {
            const HANDLE old = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                           FILE_ATTRIBUTE_NORMAL, nullptr);
            if (old == INVALID_HANDLE_VALUE)
            {
                return false;
            }
            bool moved = true;
            std::array<char, 16384> buffer{};
            DWORD read = 0;
            while (moved && ReadFile(old, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr) && read > 0)
            {
                DWORD written = 0;
                moved = WriteFile(client, buffer.data(), read, &written, nullptr) && written == read;
            }
            if (moved)
            {
                SetFilePointer(old, 0, nullptr, FILE_BEGIN);
                SetEndOfFile(old);
            }
            CloseHandle(old);
            return moved;
        }

        // No process holds the file without sharing (or there is none).
        bool CanOpen(const std::wstring& path)
        {
            const HANDLE file =
                CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
            {
                return GetLastError() != ERROR_SHARING_VIOLATION;
            }
            CloseHandle(file);
            return true;
        }

        template <typename Value>
        bool Read(std::uintptr_t address, Value& value)
        {
            return CodePatcher::ReadCode(address, std::as_writable_bytes(std::span(&value, 1)));
        }

        // An entry of library.dll's C runtime file table ([library]): its lock, which the runtime's
        // writes of the file hold, and where it keeps the file's handle.
        struct FileEntry
        {
            CRITICAL_SECTION* lock = nullptr;
            HANDLE* handle = nullptr;
        };

        // The entry whose handle is the file at path; none (null lock) when the table has no such
        // entry. Its reads cannot fault: a table that is not where the data file says finds nothing.
        FileEntry FindFileEntry(const Protocol::Library& library, const std::wstring& path)
        {
            const HMODULE module = GetModuleHandleW(std::filesystem::path(library.moduleName).c_str());
            if (module == nullptr)
            {
                return {};
            }
            const std::uintptr_t table = reinterpret_cast<std::uintptr_t>(module) + library.fileTable;
            for (std::uint32_t block = 0; block < library.fileTableBlocks; ++block)
            {
                std::uintptr_t entries = 0;
                if (!Read(table + block * sizeof(std::uintptr_t), entries) || entries == 0)
                {
                    continue;
                }
                for (std::uint32_t index = 0; index < library.fileBlockEntries; ++index)
                {
                    const std::uintptr_t entry = entries + index * library.fileEntrySize;
                    HANDLE handle = INVALID_HANDLE_VALUE;
                    if (Read(entry + library.fileEntryHandle, handle) && handle != INVALID_HANDLE_VALUE &&
                        handle != nullptr && GetFilePath(handle) == path)
                    {
                        return {reinterpret_cast<CRITICAL_SECTION*>(entry + library.fileEntryLock),
                                reinterpret_cast<HANDLE*>(entry + library.fileEntryHandle)};
                    }
                }
            }
            return {};
        }
    }

    bool UnavoidableCommunityPatchInjection::ReleaseMemoryLog()
    {
        const Protocol& data = Protocol::Get();
        const std::string& logName = data.libraryLog;
        if (logName.empty())
        {
            return true;  // not a build with library.dll's log
        }
        const std::wstring path = GetWorkingPath(std::filesystem::path(logName).wstring());
        const FileEntry entry = path.empty() || !data.library ? FileEntry{} : FindFileEntry(*data.library, path);
        if (entry.lock == nullptr)
        {
            if (!path.empty() && CanOpen(path))
            {
                Log::Write("community patch: library.dll's {} is not open in this game (released before): another game "
                           "can open it", logName);
                return true;
            }
            Log::Write("community patch: library.dll's {} is held, not through the file table [library] names: NOT "
                       "released, another game started from this folder ends at once",
                       logName);
            return false;
        }
        const std::size_t dot = logName.rfind('.');
        const std::string clientName =
            logName.substr(0, dot) + "_client" + (dot == std::string::npos ? "" : logName.substr(dot));
        const std::filesystem::path client = std::filesystem::path(path).parent_path() / clientName;
        // Under the entry's lock library.dll's runtime does not write the log: its next write goes
        // through the new handle, behind the text moved there. No other handle takes the place of the
        // closed one in library.dll.
        EnterCriticalSection(entry.lock);
        const HANDLE opened = CreateFileW(client.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
        if (opened == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            LeaveCriticalSection(entry.lock);
            Log::Write("community patch: {} cannot be made (error {}): library.dll's {} NOT released", clientName,
                       error, logName);
            return false;
        }
        CloseHandle(std::exchange(*entry.handle, opened));
        const bool moved = MoveLogText(path, opened);
        LeaveCriticalSection(entry.lock);
        Log::Write("community patch: library.dll's {} released (its log goes on in {}{}): another game can start from "
                   "this folder", logName, clientName,
                   moved ? ", what it wrote so far moved there" : "; what it wrote so far stays where it was");
        return true;
    }
}
