// truxx/game/uiWindows/CharWindows/SkinsWnd.h
//
// The game's SkinsWnd (hta.exe: truxx\game\uiWindows\CharWindows\SkinsWnd.cpp), a Wnd.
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
    struct SkinsWnd : Wnd
    {
        std::byte unknown21C[0x48];
        std::int32_t vehicleId;  // 0x264 workshop.skin-window-vehicle-id (SkinsWnd): the truck it dresses
        std::int32_t paidSkin;  // 0x268 workshop.skin-window-paid-skin (SkinsWnd): the skin paid for (its hiding puts it back on the truck)

        SkinsWnd() = delete;
        SkinsWnd(const SkinsWnd&) = delete;
        SkinsWnd& operator=(const SkinsWnd&) = delete;

        static SkinsWnd* At(std::uintptr_t address) { return reinterpret_cast<SkinsWnd*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(SkinsWnd, vehicleId) == 0x264);
    static_assert(offsetof(SkinsWnd, paidSkin) == 0x268);
}
