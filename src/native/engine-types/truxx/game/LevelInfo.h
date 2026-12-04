// truxx/game/LevelInfo.h
//
// The game's LevelInfo (its source file not named in hta.exe: placed by its family (?)).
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
    struct MapObjectNode;

#pragma pack(push, 1)
    struct LevelInfo
    {
        std::byte unknown0[0x4];
        MapObjectNode* objects;  // 0x4 map-info.level-objects-head (LevelInfo): its objects' infos by name: the map's head node

        LevelInfo() = delete;
        LevelInfo(const LevelInfo&) = delete;
        LevelInfo& operator=(const LevelInfo&) = delete;

        static LevelInfo* At(std::uintptr_t address) { return reinterpret_cast<LevelInfo*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(LevelInfo, objects) == 0x4);
}
