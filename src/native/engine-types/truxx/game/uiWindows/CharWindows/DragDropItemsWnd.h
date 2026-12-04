// truxx/game/uiWindows/CharWindows/DragDropItemsWnd.h
//
// The game's DragDropItemsWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct DragDropItemsWnd : Wnd
    {

        DragDropItemsWnd() = delete;
        DragDropItemsWnd(const DragDropItemsWnd&) = delete;
        DragDropItemsWnd& operator=(const DragDropItemsWnd&) = delete;

        static DragDropItemsWnd* At(std::uintptr_t address) { return reinterpret_cast<DragDropItemsWnd*>(address); }

        // inventory-ui.drag-window, the global at the running build's address: the window of an item being dragged; null: none
        static void*& DragWindow() { return EngineTypes::GlobalAt<void*>(EngineTypes::Address::DragDropItemsWnd_DragWindow); }
    };
#pragma pack(pop)

}
