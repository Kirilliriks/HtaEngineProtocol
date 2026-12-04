// truxx/game/uiWindows/MainWindows/ItemInfoWnd.h
//
// The game's ItemInfoWnd (its source file not named in hta.exe: placed by its family (?)), a InfoWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/MainWindows/InfoWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct ItemWnd;

#pragma pack(push, 1)
    struct ItemInfoWnd : InfoWnd
    {
        std::byte unknown22C[0x8];
        std::int32_t itemKind;  // 0x234 item-info.item-kind (ItemInfoWnd): 0 an ItemDesc's item, 1 an item slot's
        std::byte unknown238[0x2C];
        ItemWnd* slotWindow;  // 0x264 item-info.slot-window (ItemInfoWnd): the slot of item kind 1

        ItemInfoWnd() = delete;
        ItemInfoWnd(const ItemInfoWnd&) = delete;
        ItemInfoWnd& operator=(const ItemInfoWnd&) = delete;

        static ItemInfoWnd* At(std::uintptr_t address) { return reinterpret_cast<ItemInfoWnd*>(address); }

        static constexpr std::int32_t WindowId = 0x24;  // item-info.window-id (ItemInfoWnd): the UI manager's id of the item tooltip
        static constexpr std::uint32_t TextColor = 0xFF404040;  // item-info.text-color (ItemInfoWnd): every line
        static constexpr std::uint32_t NameColor = 0xFF23961B;  // item-info.name-color (ItemInfoWnd): the item's name
        static constexpr std::uint32_t WarningColor = 0xFF904040;  // item-info.warning-color (ItemInfoWnd): NotCompatible, TooRich, Broken, NoAmmo

        // item-info.line-measure (ItemInfoWnd), at the running build's address, esi the first 1, the rest on the stack: a tooltip line sized to its text
        static void MeasureLine(void* line) { EngineTypes::FunctionAt<void(__stdcall*)(void*)>(EngineTypes::Address::ItemInfoWnd_MeasureLine)(line); }
        // item-info.show-slot (ItemInfoWnd), at the running build's address, esi the first 1, the rest on the stack: the tooltip of a slot's item; it releases one reference of the slot
        static void ShowSlot(ItemInfoWnd* window, std::int32_t objectId, ItemWnd* slot) { EngineTypes::FunctionAt<void(__stdcall*)(ItemInfoWnd*, std::int32_t, ItemWnd*)>(EngineTypes::Address::ItemInfoWnd_ShowSlot)(window, objectId, slot); }
    };
#pragma pack(pop)

    static_assert(offsetof(ItemInfoWnd, itemKind) == 0x234);
    static_assert(offsetof(ItemInfoWnd, slotWindow) == 0x264);
}
