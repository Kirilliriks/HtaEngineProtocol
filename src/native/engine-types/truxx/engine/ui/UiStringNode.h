// truxx/engine/ui/UiStringNode.h
//
// The game's UiStringNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct UiStringNode
    {
        UiStringNode* left;  // 0x0 tree.node-left (UiStringNode): the head's: the first node
        UiStringNode* parent;  // 0x4 tree.node-parent (UiStringNode): the head's: the root
        UiStringNode* right;  // 0x8 tree.node-right (UiStringNode): the head's: the last node
        const char* id;  // 0xC ui-strings.node-key (UiStringNode): the key, an engine string (its text first)
        std::byte unknown10[0x8];
        const char* text;  // 0x18 ui-strings.node-value (UiStringNode): an engine string (its text first)
        std::byte unknown1C[0x9];
        std::uint8_t isNil;  // 0x25 ui-strings.node-is-nil (UiStringNode): nonzero: the head

        UiStringNode() = delete;
        UiStringNode(const UiStringNode&) = delete;
        UiStringNode& operator=(const UiStringNode&) = delete;

        static UiStringNode* At(std::uintptr_t address) { return reinterpret_cast<UiStringNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(UiStringNode, left) == 0x0);
    static_assert(offsetof(UiStringNode, parent) == 0x4);
    static_assert(offsetof(UiStringNode, right) == 0x8);
    static_assert(offsetof(UiStringNode, id) == 0xC);
    static_assert(offsetof(UiStringNode, text) == 0x18);
    static_assert(offsetof(UiStringNode, isNil) == 0x25);
}
