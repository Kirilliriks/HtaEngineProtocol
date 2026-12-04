// truxx/game/uiWindows/TalkWithNpcDlg.h
//
// The game's TalkWithNpcDlg (its source file not named in hta.exe: placed by its family (?)), a ChildPanel.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ChildPanel.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct ConversationWnd;
    struct Npc;
    struct String;

#pragma pack(push, 1)
    struct TalkWithNpcDlg : ChildPanel
    {
        std::byte unknown21C[0x8];
        ConversationWnd* conversation;  // 0x224 dialogs.talk-conversation (TalkWithNpcDlg): the conversation it made from its layout's pattern (a counted reference)
        std::byte unknown228[0x44];
        std::int32_t talkState;  // 0x26C dialogs.talk-state (TalkWithNpcDlg): ClickedState, ContinuedState or ClosedState
        std::byte unknown270[0xC];
        std::int32_t talkNpcId;  // 0x27C dialogs.talk-npc-id (TalkWithNpcDlg): the npc it talks with

        TalkWithNpcDlg() = delete;
        TalkWithNpcDlg(const TalkWithNpcDlg&) = delete;
        TalkWithNpcDlg& operator=(const TalkWithNpcDlg&) = delete;

        static TalkWithNpcDlg* At(std::uintptr_t address) { return reinterpret_cast<TalkWithNpcDlg*>(address); }

        static constexpr std::int32_t ClickedState = 0x1;  // dialogs.talk-state-clicked (TalkWithNpcDlg): talkState: a clicked npc's talk
        static constexpr std::int32_t ContinuedState = 0x2;  // dialogs.talk-state-continued (TalkWithNpcDlg): talkState: another npc of the conversation
        static constexpr std::int32_t ClosedState = 0x3;  // dialogs.talk-state-closed (TalkWithNpcDlg): talkState: closing or closed

        // dialogs.talk-with-npc-show (TalkWithNpcDlg), at the running build's address, esi, edi the first 2, the rest on the stack: the talk with the npc started (bool in al)
        static std::int32_t Show(TalkWithNpcDlg* window, std::int32_t npcId) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(TalkWithNpcDlg*, std::int32_t)>(EngineTypes::Address::TalkWithNpcDlg_Show)(window, npcId); }
        // dialogs.reply-run-script (TalkWithNpcDlg), at the running build's address, eax the first 1, the rest on the stack: a reply's Lua script, as the talk runs it (chunk ConversationWnd, g_CurrentNpc the npc)
        static std::int32_t RunReplyScript(const String* script, Npc* npc) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(const String*, Npc*)>(EngineTypes::Address::TalkWithNpcDlg_RunReplyScript)(script, npc); }
    };
#pragma pack(pop)

    static_assert(offsetof(TalkWithNpcDlg, conversation) == 0x224);
    static_assert(offsetof(TalkWithNpcDlg, talkState) == 0x26C);
    static_assert(offsetof(TalkWithNpcDlg, talkNpcId) == 0x27C);
}
