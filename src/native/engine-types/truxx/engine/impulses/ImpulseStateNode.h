// truxx/engine/impulses/ImpulseStateNode.h
//
// The game's ImpulseStateNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct ImpulseStateNode
    {
        ImpulseStateNode* left;  // 0x0 tree.node-left (ImpulseStateNode): the head's: the first node
        ImpulseStateNode* parent;  // 0x4 tree.node-parent (ImpulseStateNode): the head's: the root
        ImpulseStateNode* right;  // 0x8 tree.node-right (ImpulseStateNode): the head's: the last node
        std::int32_t impulse;  // 0xC game-impulse.state-node-key (ImpulseStateNode)
        std::uint8_t on;  // 0x10 game-impulse.state-node-on (ImpulseStateNode): the controls read it every frame

        ImpulseStateNode() = delete;
        ImpulseStateNode(const ImpulseStateNode&) = delete;
        ImpulseStateNode& operator=(const ImpulseStateNode&) = delete;

        static ImpulseStateNode* At(std::uintptr_t address) { return reinterpret_cast<ImpulseStateNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ImpulseStateNode, left) == 0x0);
    static_assert(offsetof(ImpulseStateNode, parent) == 0x4);
    static_assert(offsetof(ImpulseStateNode, right) == 0x8);
    static_assert(offsetof(ImpulseStateNode, impulse) == 0xC);
    static_assert(offsetof(ImpulseStateNode, on) == 0x10);
}
