// truxx/engine/landscape/landscapeCollision.h
//
// The game's LandscapeCollision (hta.exe: truxx\engine\landscape\landscapeCollision.cpp).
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
    struct LandscapeCollisionCell;

#pragma pack(push, 1)
    struct LandscapeCollision
    {

        LandscapeCollision() = delete;
        LandscapeCollision(const LandscapeCollision&) = delete;
        LandscapeCollision& operator=(const LandscapeCollision&) = delete;

        static LandscapeCollision* At(std::uintptr_t address) { return reinterpret_cast<LandscapeCollision*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t InWorld = 0x17C;  // landscape-collision.in-world (LandscapeCollision): the grid's offset in the world (Server::world)

        // landscape-collision.get-cell (LandscapeCollision), at the running build's address: the cell of that column and row; null outside the grid
        LandscapeCollisionCell* GetCell(std::int32_t x, std::int32_t z) { return EngineTypes::FunctionAt<LandscapeCollisionCell*(__thiscall*)(LandscapeCollision*, std::int32_t, std::int32_t)>(EngineTypes::Address::LandscapeCollision_GetCell)(this, x, z); }
        // landscape-collision.ground-height (LandscapeCollision), at the running build's address: the ground's height in metres at that heightmap point (a position's x and z times ParticleSplinter::GroundScale)
        float GroundHeight(std::int32_t column, std::int32_t row) { return EngineTypes::FunctionAt<float(__thiscall*)(LandscapeCollision*, std::int32_t, std::int32_t)>(EngineTypes::Address::LandscapeCollision_GroundHeight)(this, column, row); }
        // landscape-collision.cell-size-variable, the global at the running build's address: a cell's side in metres
        static float& CellSize() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::LandscapeCollision_CellSize); }
    };
#pragma pack(pop)

}
