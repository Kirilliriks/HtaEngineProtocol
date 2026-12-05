// truxx/Server/Objects/GadgetNode.h
//
// The game's GadgetNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct Gadget;

#pragma pack(push, 1)
    struct GadgetNode
    {
        GadgetNode* left;  // 0x0 tree.node-left (GadgetNode): the head's: the first node
        GadgetNode* parent;  // 0x4 tree.node-parent (GadgetNode): the head's: the root
        GadgetNode* right;  // 0x8 tree.node-right (GadgetNode): the head's: the last node
        std::int32_t slot;  // 0xC vehicle.gadget-node-slot (GadgetNode): the key: the cabin's gadget slot
        Gadget* object;  // 0x10 vehicle.gadget-node-object (GadgetNode)
        std::byte unknown14[0x1];
        std::uint8_t isNil;  // 0x15 vehicle.gadget-node-is-nil (GadgetNode): nonzero: the head

        GadgetNode() = delete;
        GadgetNode(const GadgetNode&) = delete;
        GadgetNode& operator=(const GadgetNode&) = delete;

        static GadgetNode* At(std::uintptr_t address) { return reinterpret_cast<GadgetNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(GadgetNode, left) == 0x0);
    static_assert(offsetof(GadgetNode, parent) == 0x4);
    static_assert(offsetof(GadgetNode, right) == 0x8);
    static_assert(offsetof(GadgetNode, slot) == 0xC);
    static_assert(offsetof(GadgetNode, object) == 0x10);
    static_assert(offsetof(GadgetNode, isNil) == 0x15);
}
