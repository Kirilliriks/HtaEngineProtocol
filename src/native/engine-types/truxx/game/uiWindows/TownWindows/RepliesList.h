// truxx/game/uiWindows/TownWindows/RepliesList.h
//
// The game's RepliesList (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct RepliesList : Wnd
    {
        std::byte unknown21C[0x8];
        std::byte* items;  // 0x224 dialogs.replies-items (RepliesList): its lines in order, ItemSize bytes each, an item's first the line
        std::byte* itemsEnd;  // 0x228 dialogs.replies-items-end (RepliesList)

        RepliesList() = delete;
        RepliesList(const RepliesList&) = delete;
        RepliesList& operator=(const RepliesList&) = delete;

        static RepliesList* At(std::uintptr_t address) { return reinterpret_cast<RepliesList*>(address); }

        static constexpr std::uint32_t ItemSize = 0x24;  // dialogs.replies-item-size (RepliesList)
        static constexpr std::int32_t FirstReplyKey = 0x2;  // dialogs.replies-first-key (RepliesList): the scan code of the key that picks the line at index 0 (1); the next ones pick the next lines
        static constexpr std::int32_t LastReplyKey = 0xB;  // dialogs.replies-last-key (RepliesList): the scan code of the last such key (0)
    };
#pragma pack(pop)

    static_assert(offsetof(RepliesList, items) == 0x224);
    static_assert(offsetof(RepliesList, itemsEnd) == 0x228);
}
