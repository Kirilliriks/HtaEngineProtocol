// truxx/game/uiWindows/TownWindows/NpcList.h
//
// The game's NpcList (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct NpcList : Wnd
    {
        std::byte unknown21C[0x8];
        std::byte* items;  // 0x224 dialogs.npc-list-items (NpcList): its npc buttons, ItemSize bytes each, an item's first the NpcButton
        std::byte* itemsEnd;  // 0x228 dialogs.npc-list-items-end (NpcList)

        NpcList() = delete;
        NpcList(const NpcList&) = delete;
        NpcList& operator=(const NpcList&) = delete;

        static NpcList* At(std::uintptr_t address) { return reinterpret_cast<NpcList*>(address); }

        static constexpr std::uint32_t ItemSize = 0x24;  // dialogs.npc-list-item-size (NpcList)
    };
#pragma pack(pop)

    static_assert(offsetof(NpcList, items) == 0x224);
    static_assert(offsetof(NpcList, itemsEnd) == 0x228);
}
