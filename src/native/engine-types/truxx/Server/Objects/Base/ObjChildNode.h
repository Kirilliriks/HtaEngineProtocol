// truxx/Server/Objects/Base/ObjChildNode.h
//
// The game's ObjChildNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct ObjChildNode
    {
        ObjChildNode* left;  // 0x0 tree.node-left (ObjChildNode): the head's: the first node
        ObjChildNode* parent;  // 0x4 tree.node-parent (ObjChildNode): the head's: the root
        ObjChildNode* right;  // 0x8 tree.node-right (ObjChildNode): the head's: the last node
        std::byte unknownC[0x4];
        Obj* object;  // 0x10 objects.object-child-node-object (ObjChildNode)
        std::byte unknown14[0x1];
        std::uint8_t isNil;  // 0x15 objects.object-child-node-is-nil (ObjChildNode): nonzero: the head

        ObjChildNode() = delete;
        ObjChildNode(const ObjChildNode&) = delete;
        ObjChildNode& operator=(const ObjChildNode&) = delete;

        static ObjChildNode* At(std::uintptr_t address) { return reinterpret_cast<ObjChildNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ObjChildNode, left) == 0x0);
    static_assert(offsetof(ObjChildNode, parent) == 0x4);
    static_assert(offsetof(ObjChildNode, right) == 0x8);
    static_assert(offsetof(ObjChildNode, object) == 0x10);
    static_assert(offsetof(ObjChildNode, isNil) == 0x15);
}
