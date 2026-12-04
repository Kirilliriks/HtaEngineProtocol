// truxx/game/PriceNode.h
//
// The game's PriceNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct PriceNode
    {
        PriceNode* left;  // 0x0 tree.node-left (PriceNode): the head's: the first node
        PriceNode* parent;  // 0x4 tree.node-parent (PriceNode): the head's: the root
        PriceNode* right;  // 0x8 tree.node-right (PriceNode): the head's: the last node
        std::int32_t prototypeId;  // 0xC map-info.price-node-prototype (PriceNode)
        float buy;  // 0x10 map-info.price-node-buy (PriceNode): what the player pays for one there
        float sell;  // 0x14 map-info.price-node-sell (PriceNode): what the player gets for one

        PriceNode() = delete;
        PriceNode(const PriceNode&) = delete;
        PriceNode& operator=(const PriceNode&) = delete;

        static PriceNode* At(std::uintptr_t address) { return reinterpret_cast<PriceNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(PriceNode, left) == 0x0);
    static_assert(offsetof(PriceNode, parent) == 0x4);
    static_assert(offsetof(PriceNode, right) == 0x8);
    static_assert(offsetof(PriceNode, prototypeId) == 0xC);
    static_assert(offsetof(PriceNode, buy) == 0x10);
    static_assert(offsetof(PriceNode, sell) == 0x14);
}
