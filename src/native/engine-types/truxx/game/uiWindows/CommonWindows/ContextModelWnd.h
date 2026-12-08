// truxx/game/uiWindows/CommonWindows/ContextModelWnd.h
//
// The game's ContextModelWnd (hta.exe: truxx\game\uiWindows\CommonWindows\ContextModelWnd.cpp), a Wnd.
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
    struct ContextModelWnd : Wnd
    {
        std::byte unknown21C[0x20];
        std::int32_t shownObject;  // 0x23C context-model-window.shown-object (ContextModelWnd): the object id whose model it shows, -1: none

        ContextModelWnd() = delete;
        ContextModelWnd(const ContextModelWnd&) = delete;
        ContextModelWnd& operator=(const ContextModelWnd&) = delete;

        static ContextModelWnd* At(std::uintptr_t address) { return reinterpret_cast<ContextModelWnd*>(address); }

        // context-model-window.remove-model (ContextModelWnd), at the running build's address, edi the first 1, the rest on the stack: the model taken out of its children: a ComplexModelWnd drops its nodes
        static void RemoveModel(ContextModelWnd* window) { EngineTypes::FunctionAt<void(__stdcall*)(ContextModelWnd*)>(EngineTypes::Address::ContextModelWnd_RemoveModel)(window); }
    };
#pragma pack(pop)

    static_assert(offsetof(ContextModelWnd, shownObject) == 0x23C);
}
