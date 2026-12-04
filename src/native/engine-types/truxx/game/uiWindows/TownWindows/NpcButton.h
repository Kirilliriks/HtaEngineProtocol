// truxx/game/uiWindows/TownWindows/NpcButton.h
//
// The game's NpcButton (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct NpcButton : Wnd
    {
        std::byte unknown21C[0x4];
        std::int32_t npcId;  // 0x220 dialogs.npc-button-npc-id (NpcButton)
        std::byte unknown224[0x8];
        Wnd* nameButton;  // 0x22C dialogs.npc-button-name-button (NpcButton): the npc's name, the talk's button

        NpcButton() = delete;
        NpcButton(const NpcButton&) = delete;
        NpcButton& operator=(const NpcButton&) = delete;

        static NpcButton* At(std::uintptr_t address) { return reinterpret_cast<NpcButton*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(NpcButton, npcId) == 0x220);
    static_assert(offsetof(NpcButton, nameButton) == 0x22C);
}
