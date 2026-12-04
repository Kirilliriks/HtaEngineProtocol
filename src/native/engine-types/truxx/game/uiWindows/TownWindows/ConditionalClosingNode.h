// truxx/game/uiWindows/TownWindows/ConditionalClosingNode.h
//
// The game's ConditionalClosingNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct ConditionalClosing;

#pragma pack(push, 1)
    struct ConditionalClosingNode
    {
        ConditionalClosingNode* next;  // 0x0 town-dialog.conditional-closing-node-next (ConditionalClosingNode): the list's next node (the head's: the first; back at the head: the end)
        std::byte unknown4[0x4];
        ConditionalClosing* entry;  // 0x8 town-dialog.conditional-closing-node-entry (ConditionalClosingNode)

        ConditionalClosingNode() = delete;
        ConditionalClosingNode(const ConditionalClosingNode&) = delete;
        ConditionalClosingNode& operator=(const ConditionalClosingNode&) = delete;

        static ConditionalClosingNode* At(std::uintptr_t address) { return reinterpret_cast<ConditionalClosingNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ConditionalClosingNode, next) == 0x0);
    static_assert(offsetof(ConditionalClosingNode, entry) == 0x8);
}
