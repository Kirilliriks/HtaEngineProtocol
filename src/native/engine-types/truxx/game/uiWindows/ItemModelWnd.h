// truxx/game/uiWindows/ItemModelWnd.h
//
// The game's ItemModelWnd (its source file not named in hta.exe: placed by its family (?)), a ModelWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ModelWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct String;

#pragma pack(push, 1)
    struct ItemModelWnd : ModelWnd
    {

        ItemModelWnd() = delete;
        ItemModelWnd(const ItemModelWnd&) = delete;
        ItemModelWnd& operator=(const ItemModelWnd&) = delete;

        static ItemModelWnd* At(std::uintptr_t address) { return reinterpret_cast<ItemModelWnd*>(address); }

        // model-window.create-from-pattern (ItemModelWnd), at the running build's address: 0: not made (not a ModelWnd, or it has no parent)
        std::int32_t CreateFromPattern(Wnd* pattern, std::int32_t replace) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(ItemModelWnd*, Wnd*, std::int32_t)>(EngineTypes::Address::ItemModelWnd_CreateFromPattern)(this, pattern, replace); }
        // model-window.item-set-base-translation (ItemModelWnd), at the running build's address, ecx, eax the first 2, the rest on the stack: where the model rests
        static void SetBaseTranslation(ItemModelWnd* window, const float* where) { EngineTypes::FunctionAt<void(__stdcall*)(ItemModelWnd*, const float*)>(EngineTypes::Address::ItemModelWnd_SetBaseTranslation)(window, where); }
        // model-window.item-set-model (ItemModelWnd), at the running build's address, esi, eax the first 2, the rest on the stack: 0: no such model; an empty name clears the window
        static std::int32_t SetModel(ItemModelWnd* window, const String* modelName, std::int32_t skinIndex, std::int32_t cfg) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(ItemModelWnd*, const String*, std::int32_t, std::int32_t)>(EngineTypes::Address::ItemModelWnd_SetModel)(window, modelName, skinIndex, cfg); }
    };
#pragma pack(pop)

}
