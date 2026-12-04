// UnavoidableCommunityPatchInjection.h
//
// Workarounds for what the community builds (Community Patch, Community Remaster) add outside the
// engine, kept together here so they go when those builds do not need them; each runs only in a
// build whose engine data names what it works around (a community build's file):
//  - ReleaseMemoryLog: their library.dll (the engine's memory pool hands its work to it, [memory]
//    pool-alloc) opens its log ([memory] library-log, memory.log) in the working directory at the
//    game's start with fopen_s - for writing that is without sharing - keeps it open until the exit
//    and does not check the open: a second game started from the same folder (the co-op's dedicated
//    server) cannot open it, and the CRT's invalid parameter check ends that game at once
//    (0xC0000409 in library.dll, before any of EngineProtocol runs there). The fix belongs into
//    library.dll: a shared open, or no log when it cannot open one.

#pragma once

namespace Engine
{
    class UnavoidableCommunityPatchInjection
    {
    public:
        UnavoidableCommunityPatchInjection() = delete;

        // This game's library.dll goes on writing its log into <name>_client<extension>
        // (memory_client.log), so another game started from this folder opens <name> itself: the
        // new file's handle takes the log's place in library.dll's C runtime file table
        // ([library]), under that entry's lock, and the log's handle is closed; what it wrote so far
        // is moved there and <name> left empty. True when another game can open <name> now (done,
        // done before, or a build without that log).
        static bool ReleaseMemoryLog();
    };
}
