// truxx/Server/Objects/CaravanTeam.h
//
// The game's CaravanTeam (its source file not named in hta.exe: placed by its family (?)), a Team.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Team.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct Vehicle;

#pragma pack(push, 1)
    struct CaravanTeam : Team
    {
        std::byte unknown130[0x4C];
        std::uint8_t waitingForPlayerToMoveOut;  // 0x17C caravan-team.waiting-for-player-to-move-out (CaravanTeam): WaitingForPlayerToMoveout (saved)

        CaravanTeam() = delete;
        CaravanTeam(const CaravanTeam&) = delete;
        CaravanTeam& operator=(const CaravanTeam&) = delete;

        static CaravanTeam* At(std::uintptr_t address) { return reinterpret_cast<CaravanTeam*>(address); }

        // caravan-team.distance-to (CaravanTeam), at the running build's address
        float DistanceTo(Vehicle* vehicle) { return EngineTypes::FunctionAt<float(__thiscall*)(CaravanTeam*, Vehicle*)>(EngineTypes::Address::CaravanTeam_DistanceTo)(this, vehicle); }
    };
#pragma pack(pop)

    static_assert(offsetof(CaravanTeam, waitingForPlayerToMoveOut) == 0x17C);
}
