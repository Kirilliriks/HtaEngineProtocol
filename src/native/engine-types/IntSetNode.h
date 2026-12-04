// IntSetNode.h
//
// The game's IntSetNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct IntSetNode
    {
        IntSetNode* left;  // 0x0 tree.node-left (IntSetNode): the head's: the first node
        IntSetNode* parent;  // 0x4 tree.node-parent (IntSetNode): the head's: the root
        IntSetNode* right;  // 0x8 tree.node-right (IntSetNode): the head's: the last node
        std::int32_t value;  // 0xC tree.int-set-node-value (IntSetNode)
        std::uint8_t colour;  // 0x10 tree.int-set-node-colour (IntSetNode): 0 red, 1 black
        std::uint8_t isNil;  // 0x11 tree.int-set-node-is-nil (IntSetNode): nonzero: the head

        IntSetNode() = delete;
        IntSetNode(const IntSetNode&) = delete;
        IntSetNode& operator=(const IntSetNode&) = delete;

        static IntSetNode* At(std::uintptr_t address) { return reinterpret_cast<IntSetNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x14;  // tree.int-set-node-bytes (IntSetNode)
    };
#pragma pack(pop)

    static_assert(offsetof(IntSetNode, left) == 0x0);
    static_assert(offsetof(IntSetNode, parent) == 0x4);
    static_assert(offsetof(IntSetNode, right) == 0x8);
    static_assert(offsetof(IntSetNode, value) == 0xC);
    static_assert(offsetof(IntSetNode, colour) == 0x10);
    static_assert(offsetof(IntSetNode, isNil) == 0x11);
}
