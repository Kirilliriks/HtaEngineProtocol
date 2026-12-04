// truxx/Server/Objects/Npc.h
//
// The game's Npc (hta.exe: truxx\Server\Objects\Npc.cpp), a Obj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Obj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Npc : Obj
    {
        std::byte unknown78[0x48];
        std::int32_t noTownJobs;  // 0xC0 dialogs.npc-no-town-jobs (Npc): nonzero: it offers no town job
        std::byte unknownC4[0x24];
        std::int32_t spokenCount;  // 0xE8 dialogs.npc-spoken-count (Npc): Lua GetSpokenCount

        Npc() = delete;
        Npc(const Npc&) = delete;
        Npc& operator=(const Npc&) = delete;

        static Npc* At(std::uintptr_t address) { return reinterpret_cast<Npc*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(Npc, noTownJobs) == 0xC0);
    static_assert(offsetof(Npc, spokenCount) == 0xE8);
}
