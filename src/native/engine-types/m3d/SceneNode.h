// m3d/SceneNode.h
//
// The game's SceneNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct SceneNode
    {
        std::byte unknown0[0xB0];
        float worldPosition[3];  // 0xB0 town.node-world-position (SceneNode): the translation row of its world matrix (?)

        SceneNode() = delete;
        SceneNode(const SceneNode&) = delete;
        SceneNode& operator=(const SceneNode&) = delete;

        static SceneNode* At(std::uintptr_t address) { return reinterpret_cast<SceneNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(SceneNode, worldPosition) == 0xB0);
}
