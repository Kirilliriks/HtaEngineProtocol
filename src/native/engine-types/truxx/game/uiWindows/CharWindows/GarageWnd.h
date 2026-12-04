// truxx/game/uiWindows/CharWindows/GarageWnd.h
//
// The game's GarageWnd (hta.exe: truxx\game\uiWindows\CharWindows\GarageWnd.cpp), a ChildPanel.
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
    struct GarageWnd : ChildPanel
    {
        std::byte unknown21C[0x60];
        std::int32_t workshopId;  // 0x27C workshop.service-page-workshop-id (GarageWnd): the workshop page's workshop, its object id: its all-services buttons serve the player's truck there

        GarageWnd() = delete;
        GarageWnd(const GarageWnd&) = delete;
        GarageWnd& operator=(const GarageWnd&) = delete;

        static GarageWnd* At(std::uintptr_t address) { return reinterpret_cast<GarageWnd*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(GarageWnd, workshopId) == 0x27C);
}
