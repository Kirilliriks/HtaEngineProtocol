// truxx/Server/Objects/Guns/CompoundGunNode.h
//
// The game's CompoundGunNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct CompoundGunNode
    {
        CompoundGunNode* left;  // 0x0 tree.node-left (CompoundGunNode): the head's: the first node
        CompoundGunNode* parent;  // 0x4 tree.node-parent (CompoundGunNode): the head's: the root
        CompoundGunNode* right;  // 0x8 tree.node-right (CompoundGunNode): the head's: the last node
        std::byte unknownC[0xC];
        Obj* object;  // 0x18 gun.compound-gun-node-object (CompoundGunNode): a member gun
        std::byte unknown1C[0x5];
        std::uint8_t isNil;  // 0x21 gun.compound-gun-node-is-nil (CompoundGunNode): nonzero: the head

        CompoundGunNode() = delete;
        CompoundGunNode(const CompoundGunNode&) = delete;
        CompoundGunNode& operator=(const CompoundGunNode&) = delete;

        static CompoundGunNode* At(std::uintptr_t address) { return reinterpret_cast<CompoundGunNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(CompoundGunNode, left) == 0x0);
    static_assert(offsetof(CompoundGunNode, parent) == 0x4);
    static_assert(offsetof(CompoundGunNode, right) == 0x8);
    static_assert(offsetof(CompoundGunNode, object) == 0x18);
    static_assert(offsetof(CompoundGunNode, isNil) == 0x21);
}
