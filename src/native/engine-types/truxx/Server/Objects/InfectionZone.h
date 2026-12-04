// truxx/Server/Objects/InfectionZone.h
//
// The game's InfectionZone (hta.exe: truxx\Server\Objects\InfectionZone.cpp), a Obj.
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
    struct InfectionZone : Obj
    {
        std::byte unknown78[0xAC];
        float spawnWait;  // 0x124 infection-zone.spawn-wait (InfectionZone): seconds before the next spawn
        float spawnTimer;  // 0x128 infection-zone.spawn-timer (InfectionZone): seconds counted up to spawnWait

        InfectionZone() = delete;
        InfectionZone(const InfectionZone&) = delete;
        InfectionZone& operator=(const InfectionZone&) = delete;

        static InfectionZone* At(std::uintptr_t address) { return reinterpret_cast<InfectionZone*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(InfectionZone, spawnWait) == 0x124);
    static_assert(offsetof(InfectionZone, spawnTimer) == 0x128);
}
