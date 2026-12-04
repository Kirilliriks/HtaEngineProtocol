// truxx/game/uiWindows/TownWindows/ConversationWnd.h
//
// The game's ConversationWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/Wnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct DynamicQuest;
    struct Npc;
    struct RepliesList;

#pragma pack(push, 1)
    struct ConversationWnd : Wnd
    {
        std::byte unknown21C[0x20];
        Wnd* npcText;  // 0x23C dialogs.conversation-npc-text (ConversationWnd): the npc's text box: its caption is the npc's current line
        RepliesList* replies;  // 0x240 dialogs.conversation-replies (ConversationWnd)
        DynamicQuest* dynamicQuest;  // 0x244 dialogs.conversation-dynamic-quest (ConversationWnd): the town job its lines are about
        Npc* npc;  // 0x248 dialogs.conversation-npc (ConversationWnd)
        std::uint32_t conversationFlags;  // 0x24C dialogs.conversation-flags (ConversationWnd): EndedFlags: ended / ending

        ConversationWnd() = delete;
        ConversationWnd(const ConversationWnd&) = delete;
        ConversationWnd& operator=(const ConversationWnd&) = delete;

        static ConversationWnd* At(std::uintptr_t address) { return reinterpret_cast<ConversationWnd*>(address); }

        static constexpr std::uint32_t EndedFlags = 0xB;  // dialogs.conversation-ended-flags (ConversationWnd): conversationFlags' bits of an ended or ending conversation
    };
#pragma pack(pop)

    static_assert(offsetof(ConversationWnd, npcText) == 0x23C);
    static_assert(offsetof(ConversationWnd, replies) == 0x240);
    static_assert(offsetof(ConversationWnd, dynamicQuest) == 0x244);
    static_assert(offsetof(ConversationWnd, npc) == 0x248);
    static_assert(offsetof(ConversationWnd, conversationFlags) == 0x24C);
}
