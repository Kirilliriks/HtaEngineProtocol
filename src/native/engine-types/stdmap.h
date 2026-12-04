// stdmap.h
//
// The game's StdMap (its source file not named in hta.exe: placed by its family (?)).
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
    struct StdMap
    {
        std::byte unknown0[0x4];
        void* head;  // 0x4 tree.map-head (StdMap): the head node (a node type of its tree)
        std::uint32_t size;  // 0x8 tree.map-size (StdMap)

        StdMap() = delete;
        StdMap(const StdMap&) = delete;
        StdMap& operator=(const StdMap&) = delete;

        static StdMap* At(std::uintptr_t address) { return reinterpret_cast<StdMap*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0xC;  // tree.map-bytes (StdMap)
    };
#pragma pack(pop)

    static_assert(offsetof(StdMap, head) == 0x4);
    static_assert(offsetof(StdMap, size) == 0x8);
}
