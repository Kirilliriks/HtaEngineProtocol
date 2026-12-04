// GameFiles.h
//
// The engine's file system ([files] in the engine data): every file the game reads goes through
// FileSystem::OpenFile, the textures too (the renderer's LoadTexture opens them there, for the
// interface's pictures as for models). An extension can redirect a file name to another file:
// whenever the engine opens the first for reading, it opens the second (from a pack or the game
// folder, e.g. a changed copy of a game picture in the extension's folder) and reads that, under
// the first one's name. OpenFile is patched the first time a file is redirected; the game's
// files are never changed.
// The file system finds a folder's file for reading only in its index of the game folder's files,
// made at the start (and given the files the game writes itself): a file another process wrote
// later is not found. OpenNewFilesFromDisk lets such a file open from the disk.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Engine
{
    class GameFiles
    {
    public:
        GameFiles() = delete;

        // The engine opens replacement whenever it opens name for reading (both relative to the
        // game folder, any case, '\' or '/'); when replacement cannot be opened, name itself. An
        // empty replacement removes the redirect. False (and why) when OpenFile cannot be patched.
        static bool RedirectFile(std::string_view name, std::string_view replacement, std::string& errorMessage);
        // The replacement RedirectFile set for name; empty when it has none.
        static std::string GetRedirect(std::string_view name);
        // From now on a file the engine cannot open for reading that is on the disk (relative to
        // the game folder) opens from there, by its full path. False (and why) when OpenFile cannot
        // be patched.
        static bool OpenNewFilesFromDisk(std::string& errorMessage);

    private:
        // bool __thiscall FileSystem::OpenFile(Stream* stream, const char* name, int mode), ret 0xC
        static int __fastcall OpenFile(std::uintptr_t fileSystem, std::uintptr_t unused, std::uintptr_t stream,
                                       const char* name, int mode);

        using OpenFileFunction = int(__fastcall*)(std::uintptr_t fileSystem, std::uintptr_t unused,
                                                  std::uintptr_t stream, const char* name, int mode);
        static inline OpenFileFunction originalOpenFile = nullptr;
        static inline bool newFilesFromDisk = false;
    };
}
