// truxx/Server/Objects/VehiclePartNode.h
//
// The game's VehiclePartNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct Obj;

#pragma pack(push, 1)
    struct VehiclePartNode
    {
        VehiclePartNode* left;  // 0x0 tree.node-left (VehiclePartNode): the head's: the first node
        VehiclePartNode* parent;  // 0x4 tree.node-parent (VehiclePartNode): the head's: the root
        VehiclePartNode* right;  // 0x8 tree.node-right (VehiclePartNode): the head's: the last node
        const char* slotName;  // 0xC complex-physic-obj.part-node-name (VehiclePartNode): the key, an engine string (its text first)
        std::byte unknown10[0x8];
        Obj* object;  // 0x18 vehicle.part-node-object (VehiclePartNode): the part
        std::byte unknown1C[0x1];
        std::uint8_t isNil;  // 0x1D vehicle.part-node-is-nil (VehiclePartNode): nonzero: the head

        VehiclePartNode() = delete;
        VehiclePartNode(const VehiclePartNode&) = delete;
        VehiclePartNode& operator=(const VehiclePartNode&) = delete;

        static VehiclePartNode* At(std::uintptr_t address) { return reinterpret_cast<VehiclePartNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(VehiclePartNode, left) == 0x0);
    static_assert(offsetof(VehiclePartNode, parent) == 0x4);
    static_assert(offsetof(VehiclePartNode, right) == 0x8);
    static_assert(offsetof(VehiclePartNode, slotName) == 0xC);
    static_assert(offsetof(VehiclePartNode, object) == 0x18);
    static_assert(offsetof(VehiclePartNode, isNil) == 0x1D);
}
