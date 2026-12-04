// truxx/Server/Objects/ResourceCoefficientNode.h
//
// The game's ResourceCoefficientNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct ResourceCoefficientNode
    {
        ResourceCoefficientNode* left;  // 0x0 tree.node-left (ResourceCoefficientNode): the head's: the first node
        ResourceCoefficientNode* parent;  // 0x4 tree.node-parent (ResourceCoefficientNode): the head's: the root
        ResourceCoefficientNode* right;  // 0x8 tree.node-right (ResourceCoefficientNode): the head's: the last node
        std::int32_t resourceType;  // 0xC tree.int-map-node-key (ResourceCoefficientNode)
        float coefficient;  // 0x10 tree.int-map-node-value (ResourceCoefficientNode)
        std::byte unknown14[0x1];
        std::uint8_t isNil;  // 0x15 tree.int-map-node-is-nil (ResourceCoefficientNode): nonzero: the head

        ResourceCoefficientNode() = delete;
        ResourceCoefficientNode(const ResourceCoefficientNode&) = delete;
        ResourceCoefficientNode& operator=(const ResourceCoefficientNode&) = delete;

        static ResourceCoefficientNode* At(std::uintptr_t address) { return reinterpret_cast<ResourceCoefficientNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ResourceCoefficientNode, left) == 0x0);
    static_assert(offsetof(ResourceCoefficientNode, parent) == 0x4);
    static_assert(offsetof(ResourceCoefficientNode, right) == 0x8);
    static_assert(offsetof(ResourceCoefficientNode, resourceType) == 0xC);
    static_assert(offsetof(ResourceCoefficientNode, coefficient) == 0x10);
    static_assert(offsetof(ResourceCoefficientNode, isNil) == 0x15);
}
