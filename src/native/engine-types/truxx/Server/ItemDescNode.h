// truxx/Server/ItemDescNode.h
//
// The game's ItemDescNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct ItemDesc;

#pragma pack(push, 1)
    struct ItemDescNode
    {
        ItemDescNode* left;  // 0x0 tree.node-left (ItemDescNode): the head's: the first node
        ItemDescNode* parent;  // 0x4 tree.node-parent (ItemDescNode): the head's: the root
        ItemDescNode* right;  // 0x8 tree.node-right (ItemDescNode): the head's: the last node
        std::int32_t key;  // 0xC tree.int-map-node-key (ItemDescNode): an object id
        ItemDesc* item;  // 0x10 tree.int-map-node-value (ItemDescNode)
        std::uint8_t colour;  // 0x14 tree.int-map-node-colour (ItemDescNode): 0 red, 1 black
        std::uint8_t isNil;  // 0x15 tree.int-map-node-is-nil (ItemDescNode): nonzero: the head

        ItemDescNode() = delete;
        ItemDescNode(const ItemDescNode&) = delete;
        ItemDescNode& operator=(const ItemDescNode&) = delete;

        static ItemDescNode* At(std::uintptr_t address) { return reinterpret_cast<ItemDescNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x18;  // tree.int-map-node-bytes (ItemDescNode)
    };
#pragma pack(pop)

    static_assert(offsetof(ItemDescNode, left) == 0x0);
    static_assert(offsetof(ItemDescNode, parent) == 0x4);
    static_assert(offsetof(ItemDescNode, right) == 0x8);
    static_assert(offsetof(ItemDescNode, key) == 0xC);
    static_assert(offsetof(ItemDescNode, item) == 0x10);
    static_assert(offsetof(ItemDescNode, colour) == 0x14);
    static_assert(offsetof(ItemDescNode, isNil) == 0x15);
}
