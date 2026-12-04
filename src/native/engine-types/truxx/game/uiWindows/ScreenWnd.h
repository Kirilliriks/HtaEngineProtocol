// truxx/game/uiWindows/ScreenWnd.h
//
// The game's ScreenWnd (its source file not named in hta.exe: placed by its family (?)), a ChildPanel.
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
#pragma pack(push, 1)
    struct ScreenWnd : ChildPanel
    {

        ScreenWnd() = delete;
        ScreenWnd(const ScreenWnd&) = delete;
        ScreenWnd& operator=(const ScreenWnd&) = delete;

        static ScreenWnd* At(std::uintptr_t address) { return reinterpret_cast<ScreenWnd*>(address); }
    };
#pragma pack(pop)

}
