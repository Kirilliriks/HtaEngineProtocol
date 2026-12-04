// truxx/engine/ui/ComboBoxWnd.h
//
// The game's ComboBoxWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct ComboBoxWnd : Wnd
    {

        ComboBoxWnd() = delete;
        ComboBoxWnd(const ComboBoxWnd&) = delete;
        ComboBoxWnd& operator=(const ComboBoxWnd&) = delete;

        static ComboBoxWnd* At(std::uintptr_t address) { return reinterpret_cast<ComboBoxWnd*>(address); }

        // function table +0x148, options.combo-add-item-function (ComboBoxWnd): its index
        std::int32_t AddItem(const String* text) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(ComboBoxWnd*, const String*)>(this, 0x148)(this, text); }
        // function table +0x16C, options.combo-selected-function (ComboBoxWnd): -1: none
        std::int32_t GetSelected() { return EngineTypes::Virtual<std::int32_t(__thiscall*)(ComboBoxWnd*)>(this, 0x16C)(this); }
        // function table +0x170, options.combo-select-function (ComboBoxWnd)
        void Select(std::int32_t index) { EngineTypes::Virtual<void(__thiscall*)(ComboBoxWnd*, std::int32_t)>(this, 0x170)(this, index); }
        // function table +0x160, options.combo-count-function (ComboBoxWnd)
        std::int32_t GetCount() { return EngineTypes::Virtual<std::int32_t(__thiscall*)(ComboBoxWnd*)>(this, 0x160)(this); }
        // function table +0x164, options.combo-item-data-function (ComboBoxWnd)
        std::int32_t GetItemData(std::int32_t index) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(ComboBoxWnd*, std::int32_t)>(this, 0x164)(this, index); }
        // function table +0x15C, options.combo-clear-function (ComboBoxWnd)
        void Clear() { EngineTypes::Virtual<void(__thiscall*)(ComboBoxWnd*)>(this, 0x15C)(this); }
    };
#pragma pack(pop)

}
