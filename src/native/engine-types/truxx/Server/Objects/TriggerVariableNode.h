// truxx/Server/Objects/TriggerVariableNode.h
//
// The game's TriggerVariableNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct TriggerVariableNode
    {
        TriggerVariableNode* left;  // 0x0 tree.node-left (TriggerVariableNode): the head's: the first node
        TriggerVariableNode* parent;  // 0x4 tree.node-parent (TriggerVariableNode): the head's: the root
        TriggerVariableNode* right;  // 0x8 tree.node-right (TriggerVariableNode): the head's: the last node
        const char* name;  // 0xC trigger.variable-node-name (TriggerVariableNode): the key, an engine string (its text first)
        std::byte unknown10[0x8];
        std::byte value;  // 0x18 trigger.variable-node-value (TriggerVariableNode): the AIParam, by value
        std::byte unknown19[0x1C];
        std::uint8_t isNil;  // 0x35 trigger.variable-node-is-nil (TriggerVariableNode): nonzero: the head

        TriggerVariableNode() = delete;
        TriggerVariableNode(const TriggerVariableNode&) = delete;
        TriggerVariableNode& operator=(const TriggerVariableNode&) = delete;

        static TriggerVariableNode* At(std::uintptr_t address) { return reinterpret_cast<TriggerVariableNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(TriggerVariableNode, left) == 0x0);
    static_assert(offsetof(TriggerVariableNode, parent) == 0x4);
    static_assert(offsetof(TriggerVariableNode, right) == 0x8);
    static_assert(offsetof(TriggerVariableNode, name) == 0xC);
    static_assert(offsetof(TriggerVariableNode, value) == 0x18);
    static_assert(offsetof(TriggerVariableNode, isNil) == 0x35);
}
