// truxx/game/uiWindows/OptionsWnd.h
//
// The game's OptionsWnd (its source file not named in hta.exe: placed by its family (?)), a ModalWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/ModalWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct OptionsWnd : ModalWnd
    {
        std::byte unknown21C[0x8];
        std::int32_t currentTab;  // 0x224 options.current-tab (OptionsWnd): NoTab: none

        OptionsWnd() = delete;
        OptionsWnd(const OptionsWnd&) = delete;
        OptionsWnd& operator=(const OptionsWnd&) = delete;

        static OptionsWnd* At(std::uintptr_t address) { return reinterpret_cast<OptionsWnd*>(address); }

        static constexpr std::int32_t NoTab = 0x4;  // options.no-tab (OptionsWnd)

        // function table +0x12C, options.select-no-tab-function (OptionsWnd): its page leaves as for another tab
        void SelectNoTab() { EngineTypes::Virtual<void(__thiscall*)(OptionsWnd*)>(this, 0x12C)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(OptionsWnd, currentTab) == 0x224);
}
