// truxx/game/uiWindows/TownWindows/ReplyLine.h
//
// The game's ReplyLine (its source file not named in hta.exe: placed by its family (?)), a ButtonWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/ButtonWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct Reply;

#pragma pack(push, 1)
    struct ReplyLine : ButtonWnd
    {
        std::byte unknown21C[0x20];
        std::int32_t index;  // 0x23C dialogs.reply-line-index (ReplyLine): its place in the list (its caption's number - 1)
        Reply* reply;  // 0x240 dialogs.reply-line-reply (ReplyLine): null: a line without one

        ReplyLine() = delete;
        ReplyLine(const ReplyLine&) = delete;
        ReplyLine& operator=(const ReplyLine&) = delete;

        static ReplyLine* At(std::uintptr_t address) { return reinterpret_cast<ReplyLine*>(address); }

        // dialogs.reply-line-hover-color, the global at the running build's address: the text colour of a line under the mouse
        static std::uint32_t& HoverColor() { return EngineTypes::GlobalAt<std::uint32_t>(EngineTypes::Address::ReplyLine_HoverColor); }
        // dialogs.reply-line-color, the global at the running build's address: the text colour of the other lines
        static std::uint32_t& Color() { return EngineTypes::GlobalAt<std::uint32_t>(EngineTypes::Address::ReplyLine_Color); }
    };
#pragma pack(pop)

    static_assert(offsetof(ReplyLine, index) == 0x23C);
    static_assert(offsetof(ReplyLine, reply) == 0x240);
}
