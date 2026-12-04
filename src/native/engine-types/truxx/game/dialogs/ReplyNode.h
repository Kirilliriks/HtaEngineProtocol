// truxx/game/dialogs/ReplyNode.h
//
// The game's ReplyNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct ReplyNode
    {
        ReplyNode* left;  // 0x0 tree.node-left (ReplyNode): the head's: the first node
        ReplyNode* parent;  // 0x4 tree.node-parent (ReplyNode): the head's: the root
        ReplyNode* right;  // 0x8 tree.node-right (ReplyNode): the head's: the last node
        const char* name;  // 0xC dialogs.replies-node-key (ReplyNode): the key, an engine string (its text first)
        std::byte unknown10[0x8];
        void* reply;  // 0x18 dialogs.replies-node-value (ReplyNode): the Reply
        std::byte unknown1C[0x1];
        std::uint8_t isNil;  // 0x1D dialogs.replies-node-is-nil (ReplyNode): nonzero: the head

        ReplyNode() = delete;
        ReplyNode(const ReplyNode&) = delete;
        ReplyNode& operator=(const ReplyNode&) = delete;

        static ReplyNode* At(std::uintptr_t address) { return reinterpret_cast<ReplyNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ReplyNode, left) == 0x0);
    static_assert(offsetof(ReplyNode, parent) == 0x4);
    static_assert(offsetof(ReplyNode, right) == 0x8);
    static_assert(offsetof(ReplyNode, name) == 0xC);
    static_assert(offsetof(ReplyNode, reply) == 0x18);
    static_assert(offsetof(ReplyNode, isNil) == 0x1D);
}
