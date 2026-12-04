// truxx/game/uiWindows/CharWindows/InventoryWnd.h
//
// The game's InventoryWnd (hta.exe: truxx\game\uiWindows\CharWindows\InventoryWnd.cpp), a ChildPanel.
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
#pragma pack(push, 1)
    struct InventoryWnd : ChildPanel
    {
        std::byte unknown21C[0x4];
        std::int32_t vehicleId;  // 0x220 inventory-ui.truck-window-vehicle-id (InventoryWnd): the vehicle whose slots and trunk it shows, -1: none

        InventoryWnd() = delete;
        InventoryWnd(const InventoryWnd&) = delete;
        InventoryWnd& operator=(const InventoryWnd&) = delete;

        static InventoryWnd* At(std::uintptr_t address) { return reinterpret_cast<InventoryWnd*>(address); }

        // inventory-ui.truck-window-set-vehicle (InventoryWnd), at the running build's address: while it is open: its slots' and trunk's cells made anew from that vehicle
        void SetVehicle(std::int32_t objectId) { EngineTypes::FunctionAt<void(__thiscall*)(InventoryWnd*, std::int32_t)>(EngineTypes::Address::InventoryWnd_SetVehicle)(this, objectId); }
    };
#pragma pack(pop)

    static_assert(offsetof(InventoryWnd, vehicleId) == 0x220);
}
