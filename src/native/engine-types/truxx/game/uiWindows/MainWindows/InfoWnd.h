// truxx/game/uiWindows/MainWindows/InfoWnd.h
//
// The game's InfoWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct InfoLine;

#pragma pack(push, 1)
    struct InfoWnd : Wnd
    {
        std::byte unknown21C[0x8];
        InfoLine* linesBegin;  // 0x224 item-info.lines-begin (InfoWnd): its first line (InfoLine::Size bytes each)
        InfoLine* linesEnd;  // 0x228 item-info.lines-end (InfoWnd): past the last

        InfoWnd() = delete;
        InfoWnd(const InfoWnd&) = delete;
        InfoWnd& operator=(const InfoWnd&) = delete;

        static InfoWnd* At(std::uintptr_t address) { return reinterpret_cast<InfoWnd*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(InfoWnd, linesBegin) == 0x224);
    static_assert(offsetof(InfoWnd, linesEnd) == 0x228);
}
