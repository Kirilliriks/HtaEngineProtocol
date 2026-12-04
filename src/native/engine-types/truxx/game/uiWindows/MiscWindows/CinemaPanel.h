// truxx/game/uiWindows/MiscWindows/CinemaPanel.h
//
// The game's CinemaPanel (hta.exe: truxx\game\uiWindows\MiscWindows\CinemaPanel.cpp), a Wnd.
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
#pragma pack(push, 1)
    struct CinemaPanel : Wnd
    {
        std::byte unknown21C[0x14];
        std::int32_t linesQueued;  // 0x230 cinema-panel.lines-queued (CinemaPanel): the lines queued (its deque's size)
        std::byte unknown234[0x80];
        std::uint8_t lineShown;  // 0x2B4 cinema-panel.line-shown (CinemaPanel): a line is shown

        CinemaPanel() = delete;
        CinemaPanel(const CinemaPanel&) = delete;
        CinemaPanel& operator=(const CinemaPanel&) = delete;

        static CinemaPanel* At(std::uintptr_t address) { return reinterpret_cast<CinemaPanel*>(address); }

        // cinema-panel.find (CinemaPanel), at the running build's address, __stdcall: the UI manager's cinema panel, null without one
        static CinemaPanel* Find() { return EngineTypes::FunctionAt<CinemaPanel*(__stdcall*)()>(EngineTypes::Address::CinemaPanel_Find)(); }
    };
#pragma pack(pop)

    static_assert(offsetof(CinemaPanel, linesQueued) == 0x230);
    static_assert(offsetof(CinemaPanel, lineShown) == 0x2B4);
}
