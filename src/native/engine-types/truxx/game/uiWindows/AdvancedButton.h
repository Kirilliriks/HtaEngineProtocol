// truxx/game/uiWindows/AdvancedButton.h
//
// The game's AdvancedButton (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct AdvancedButton : Wnd
    {
        std::byte unknown21C[0x34];
        std::int32_t objectId;  // 0x250 workshop.service-item-object-id (AdvancedButton): a service list's item (RepairButton, RefuelButton, RechargeButton, its children): the object it serves (?: theirs, kept in their base)
        std::int32_t workshopId;  // 0x254 workshop.service-item-workshop-id (AdvancedButton): ... its workshop's object id

        AdvancedButton() = delete;
        AdvancedButton(const AdvancedButton&) = delete;
        AdvancedButton& operator=(const AdvancedButton&) = delete;

        static AdvancedButton* At(std::uintptr_t address) { return reinterpret_cast<AdvancedButton*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(AdvancedButton, objectId) == 0x250);
    static_assert(offsetof(AdvancedButton, workshopId) == 0x254);
}
