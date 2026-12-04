// truxx/game/uiWindows/CharWindows/ItemDragMessage.h
//
// The game's ItemDragMessage (its source file not named in hta.exe: placed by its family (?)).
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
    struct ItemDragMessage
    {
        Wnd* destination;  // 0x0 inventory-ui.drag-message-destination (ItemDragMessage)
        Wnd* source;  // 0x4 inventory-ui.drag-message-source (ItemDragMessage): the window the item comes from

        ItemDragMessage() = delete;
        ItemDragMessage(const ItemDragMessage&) = delete;
        ItemDragMessage& operator=(const ItemDragMessage&) = delete;

        static ItemDragMessage* At(std::uintptr_t address) { return reinterpret_cast<ItemDragMessage*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ItemDragMessage, destination) == 0x0);
    static_assert(offsetof(ItemDragMessage, source) == 0x4);
}
