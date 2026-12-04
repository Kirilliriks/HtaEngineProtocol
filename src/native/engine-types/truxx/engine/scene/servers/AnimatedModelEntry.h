// truxx/engine/scene/servers/AnimatedModelEntry.h
//
// The game's AnimatedModelEntry (its source file not named in hta.exe: placed by its family (?)).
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
    struct AnimatedModelBlock;

#pragma pack(push, 1)
    struct AnimatedModelEntry
    {
        AnimatedModelBlock* block;  // 0x0 animated-models.entry-model (AnimatedModelEntry): the model's block
        const char* name;  // 0x4 animated-models.entry-name (AnimatedModelEntry): the model's id (a String, its text first)

        AnimatedModelEntry() = delete;
        AnimatedModelEntry(const AnimatedModelEntry&) = delete;
        AnimatedModelEntry& operator=(const AnimatedModelEntry&) = delete;

        static AnimatedModelEntry* At(std::uintptr_t address) { return reinterpret_cast<AnimatedModelEntry*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x68;  // animated-models.entry-size (AnimatedModelEntry)
    };
#pragma pack(pop)

    static_assert(offsetof(AnimatedModelEntry, block) == 0x0);
    static_assert(offsetof(AnimatedModelEntry, name) == 0x4);
}
