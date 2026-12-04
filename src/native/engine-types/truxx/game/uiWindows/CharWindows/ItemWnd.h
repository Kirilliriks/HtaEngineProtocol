// truxx/game/uiWindows/CharWindows/ItemWnd.h
//
// The game's ItemWnd (its source file not named in hta.exe: placed by its family (?)), a DragDropItemsWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/CharWindows/DragDropItemsWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct ItemWnd : DragDropItemsWnd
    {
        std::byte unknown21C[0x18];
        std::int32_t state;  // 0x234 item-window.state (ItemWnd): StateSuitable: highlighted for the item under the mouse
        std::byte unknown238[0x60];
        const char* highlightPane;  // 0x298 item-window.highlight-pane (ItemWnd): its highlight's pane in the frames file (a string object, its char* first)
        std::byte unknown29C[0x10];
        std::int32_t objectId;  // 0x2AC item-window.object-id (ItemWnd): the object in the slot, -1: none

        ItemWnd() = delete;
        ItemWnd(const ItemWnd&) = delete;
        ItemWnd& operator=(const ItemWnd&) = delete;

        static ItemWnd* At(std::uintptr_t address) { return reinterpret_cast<ItemWnd*>(address); }

        static constexpr std::int32_t StateSuitable = 0x5;  // item-window.state-suitable (ItemWnd)
    };
#pragma pack(pop)

    static_assert(offsetof(ItemWnd, state) == 0x234);
    static_assert(offsetof(ItemWnd, highlightPane) == 0x298);
    static_assert(offsetof(ItemWnd, objectId) == 0x2AC);
}
