// truxx/Server/Objects/Team.h
//
// The game's Team (its source file not named in hta.exe: placed by its family (?)), a Obj.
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
    struct Vehicle;

#pragma pack(push, 1)
    struct Team : Obj
    {
        std::byte unknown78[0x48];
        std::uint8_t removeWhenEmpty;  // 0xC0 team.remove-when-empty (Team): RemoveWhenChildrenDead: with no vehicle its think removes it
        std::byte unknownC1[0x67];
        Vehicle** vehicles;  // 0x128 team.vehicles (Team): its vehicles, begin
        Vehicle** vehiclesEnd;  // 0x12C team.vehicles-end (Team)

        Team() = delete;
        Team(const Team&) = delete;
        Team& operator=(const Team&) = delete;

        static Team* At(std::uintptr_t address) { return reinterpret_cast<Team*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(Team, removeWhenEmpty) == 0xC0);
    static_assert(offsetof(Team, vehicles) == 0x128);
    static_assert(offsetof(Team, vehiclesEnd) == 0x12C);
}
