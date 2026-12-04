// truxx/engine/ui/StringsListBoxWnd.h
//
// The game's StringsListBoxWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct String;

#pragma pack(push, 1)
    struct StringsListBoxWnd : Wnd
    {
        std::byte unknown21C[0x8];
        std::byte* itemsBegin;  // 0x224 list-box.items-begin (StringsListBoxWnd): its first item (ItemSize bytes each)
        std::byte* itemsEnd;  // 0x228 list-box.items-end (StringsListBoxWnd)
        std::byte unknown22C[0x4];
        std::int32_t selection;  // 0x230 list-box.selection (StringsListBoxWnd): the selected index

        StringsListBoxWnd() = delete;
        StringsListBoxWnd(const StringsListBoxWnd&) = delete;
        StringsListBoxWnd& operator=(const StringsListBoxWnd&) = delete;

        static StringsListBoxWnd* At(std::uintptr_t address) { return reinterpret_cast<StringsListBoxWnd*>(address); }

        static constexpr std::uint32_t ItemSize = 0x2C;  // list-box.item-size (StringsListBoxWnd)

        // function table +0x11C, list-box.select-function (StringsListBoxWnd)
        void SetSelection(std::int32_t index) { EngineTypes::Virtual<void(__thiscall*)(StringsListBoxWnd*, std::int32_t)>(this, 0x11C)(this, index); }

        // list-box.add-item (StringsListBoxWnd), at the running build's address
        std::int32_t AddItem(const String* item) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(StringsListBoxWnd*, const String*)>(EngineTypes::Address::StringsListBoxWnd_AddItem)(this, item); }
        // list-box.clear (StringsListBoxWnd), at the running build's address
        void Clear() { EngineTypes::FunctionAt<void(__thiscall*)(StringsListBoxWnd*)>(EngineTypes::Address::StringsListBoxWnd_Clear)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(StringsListBoxWnd, itemsBegin) == 0x224);
    static_assert(offsetof(StringsListBoxWnd, itemsEnd) == 0x228);
    static_assert(offsetof(StringsListBoxWnd, selection) == 0x230);
}
