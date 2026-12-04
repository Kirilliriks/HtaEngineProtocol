// truxx/game/UiMisc/Reply.h
//
// The game's Reply (hta.exe: truxx\game\UiMisc\Reply.cpp).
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
    struct Reply
    {
        const char* name;  // 0x0 dialogs.reply-name (Reply): an engine string (its text first)
        std::byte unknown4[0x8];
        const char* text;  // 0xC dialogs.reply-text (Reply): an engine string
        std::byte unknown10[0x8];
        std::int32_t role;  // 0x18 dialogs.reply-role (Reply): PlayerRole, else the npc's line
        const char* condition;  // 0x1C dialogs.reply-condition (Reply): its script condition, an engine string
        std::byte unknown20[0x8];
        const char* result;  // 0x28 dialogs.reply-result (Reply): its script result, an engine string

        Reply() = delete;
        Reply(const Reply&) = delete;
        Reply& operator=(const Reply&) = delete;

        static Reply* At(std::uintptr_t address) { return reinterpret_cast<Reply*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t PlayerRole = 0x0;  // dialogs.reply-role-player (Reply): role: a reply the player picks
    };
#pragma pack(pop)

    static_assert(offsetof(Reply, name) == 0x0);
    static_assert(offsetof(Reply, text) == 0xC);
    static_assert(offsetof(Reply, role) == 0x18);
    static_assert(offsetof(Reply, condition) == 0x1C);
    static_assert(offsetof(Reply, result) == 0x28);
}
