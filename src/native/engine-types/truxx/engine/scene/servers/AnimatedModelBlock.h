// truxx/engine/scene/servers/AnimatedModelBlock.h
//
// The game's AnimatedModelBlock (its source file not named in hta.exe: placed by its family (?)).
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
    struct AnimModel;

#pragma pack(push, 1)
    struct AnimatedModelBlock
    {
        std::byte unknown0[0x200];
        AnimModel* model;  // 0x200 animated-models.entry-block-model (AnimatedModelBlock): what the server's get hands out

        AnimatedModelBlock() = delete;
        AnimatedModelBlock(const AnimatedModelBlock&) = delete;
        AnimatedModelBlock& operator=(const AnimatedModelBlock&) = delete;

        static AnimatedModelBlock* At(std::uintptr_t address) { return reinterpret_cast<AnimatedModelBlock*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(AnimatedModelBlock, model) == 0x200);
}
