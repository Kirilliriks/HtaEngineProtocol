// truxx/engine/landscape/LandscapeCollisionCell.h
//
// The game's LandscapeCollisionCell (its source file not named in hta.exe: placed by its family (?)).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct LandscapeCollisionCell
    {
        std::byte unknown0[0xC];
        std::uint8_t active;  // 0xC landscape-collision.cell-active (LandscapeCollisionCell): an awake object with a body is in the cell: its collisions are on

        LandscapeCollisionCell() = delete;
        LandscapeCollisionCell(const LandscapeCollisionCell&) = delete;
        LandscapeCollisionCell& operator=(const LandscapeCollisionCell&) = delete;

        static LandscapeCollisionCell* At(std::uintptr_t address) { return reinterpret_cast<LandscapeCollisionCell*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(LandscapeCollisionCell, active) == 0xC);
}
