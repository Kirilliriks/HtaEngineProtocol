// truxx/Server/Objects/Path.h
//
// The game's Path (its source file not named in hta.exe: placed by its family (?)).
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
    struct Path
    {
        std::byte unknown0[0x4];
        std::byte* pointsBegin;  // 0x4 town.path-points-begin (Path): its points, 8 bytes each (x, z)
        std::byte* pointsEnd;  // 0x8 town.path-points-end (Path)

        Path() = delete;
        Path(const Path&) = delete;
        Path& operator=(const Path&) = delete;

        static Path* At(std::uintptr_t address) { return reinterpret_cast<Path*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Path, pointsBegin) == 0x4);
    static_assert(offsetof(Path, pointsEnd) == 0x8);
}
