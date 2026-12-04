// truxx/game/uiWindows/CharWindows/GroundWnd.h
//
// The game's GroundWnd (hta.exe: truxx\game\uiWindows\CharWindows\GroundWnd.cpp), a ChildPanel.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ChildPanel.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct RepositoryWnd;

#pragma pack(push, 1)
    struct GroundWnd : ChildPanel
    {
        std::byte unknown21C[0x4];
        std::int32_t vehicleId;  // 0x220 inventory-ui.inventory-window-vehicle-id (GroundWnd): the vehicle whose ground it shows, -1: none
        std::byte unknown224[0x3C];
        RepositoryWnd* groundView;  // 0x260 inventory-ui.inventory-window-ground-view (GroundWnd): the cells of the ground's items

        GroundWnd() = delete;
        GroundWnd(const GroundWnd&) = delete;
        GroundWnd& operator=(const GroundWnd&) = delete;

        static GroundWnd* At(std::uintptr_t address) { return reinterpret_cast<GroundWnd*>(address); }

        // inventory-ui.inventory-window-fill (GroundWnd), at the running build's address, eax the first 1, the rest on the stack: the vehicle's ground from the chests near it, and the ground view from it
        static void Fill(GroundWnd* window) { EngineTypes::FunctionAt<void(__stdcall*)(GroundWnd*)>(EngineTypes::Address::GroundWnd_Fill)(window); }
    };
#pragma pack(pop)

    static_assert(offsetof(GroundWnd, vehicleId) == 0x220);
    static_assert(offsetof(GroundWnd, groundView) == 0x260);
}
