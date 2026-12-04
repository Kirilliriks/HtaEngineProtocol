// truxx/Server/Level.h
//
// The game's Level (its source file not named in hta.exe: placed by its family (?)).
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
    struct Level
    {
        std::byte unknown0[0x5C];
        const char* name;  // 0x5C level.name (Level): what GetLevelName returns

        Level() = delete;
        Level(const Level&) = delete;
        Level& operator=(const Level&) = delete;

        static Level* At(std::uintptr_t address) { return reinterpret_cast<Level*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Level, name) == 0x5C);
}
