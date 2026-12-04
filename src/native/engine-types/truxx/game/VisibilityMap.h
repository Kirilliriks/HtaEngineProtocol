// truxx/game/VisibilityMap.h
//
// The game's VisibilityMap (its source file not named in hta.exe: placed by its family (?)).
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
    struct VisibilityMap
    {
        std::byte unknown0[0x4];
        std::int32_t* cells;  // 0x4 map-visibility.cells (VisibilityMap): its explored squares (1: shown)
        std::int32_t* cellsEnd;  // 0x8 map-visibility.cells-end (VisibilityMap)
        std::byte unknownC[0x1C];
        const char* levelName;  // 0x28 map-visibility.level-name (VisibilityMap): an engine string

        VisibilityMap() = delete;
        VisibilityMap(const VisibilityMap&) = delete;
        VisibilityMap& operator=(const VisibilityMap&) = delete;

        static VisibilityMap* At(std::uintptr_t address) { return reinterpret_cast<VisibilityMap*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(VisibilityMap, cells) == 0x4);
    static_assert(offsetof(VisibilityMap, cellsEnd) == 0x8);
    static_assert(offsetof(VisibilityMap, levelName) == 0x28);
}
