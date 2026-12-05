// AddressSpaceLog.h - writes to engine-protocol.log what fills the game's address space.
//
// hta.exe of the Community Patch and Remaster is large address aware: the game has 4 GB of address space, and code
// that reads an address above 2 GB as a negative number breaks once the game's memory reaches there (D3DX's effect
// handles, linked into dxrender9.dll, tell a name from a record by the sign). Every level's load logs the space in
// use by kind (modules, mapped files, private memory), what of it lies above 2 GB, the free space, and its largest
// users, so a log shows what takes the space and whether it grows from level to level.

#pragma once

#include <string_view>

namespace Engine
{
    class AddressSpaceLog
    {
    public:
        AddressSpaceLog() = delete;

        // Walks the address space (VirtualQuery) and the heaps (HeapSummary) and logs them in five lines; when: what it
        // is logged for (a level's name). Any thread; takes a few milliseconds.
        static void Write(std::string_view when);
    };
}
