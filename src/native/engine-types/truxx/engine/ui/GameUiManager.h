// truxx/engine/ui/GameUiManager.h
//
// The game's GameUiManager (hta.exe: truxx\engine\ui\GameUiManager.cpp).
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
    struct Wnd;

#pragma pack(push, 1)
    struct GameUiManager
    {

        GameUiManager() = delete;
        GameUiManager(const GameUiManager&) = delete;
        GameUiManager& operator=(const GameUiManager&) = delete;

        static GameUiManager* At(std::uintptr_t address) { return reinterpret_cast<GameUiManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x24, ui.manager-base-get-window-function (GameUiManager): the window under the id into window, a counted reference (null: none); returns window
        Wnd** GetWindow(Wnd** window, std::int32_t windowId) { return EngineTypes::Virtual<Wnd**(__thiscall*)(GameUiManager*, Wnd**, std::int32_t)>(this, 0x24)(this, window, windowId); }
    };
#pragma pack(pop)

}
