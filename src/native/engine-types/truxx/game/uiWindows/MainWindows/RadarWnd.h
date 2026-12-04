// truxx/game/uiWindows/MainWindows/RadarWnd.h
//
// The game's RadarWnd (hta.exe: truxx\game\uiWindows\MainWindows\RadarWnd.cpp), a Wnd.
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
    struct RadarWnd : Wnd
    {
        std::byte unknown21C[0x260];
        float scanRadius;  // 0x47C radar.scan-radius (RadarWnd): metres
        std::byte unknown480[0x60];
        std::uint8_t showNavPoints;  // 0x4E0 radar.show-nav-points (RadarWnd)
        std::uint8_t showVehicles;  // 0x4E1 radar.show-vehicles (RadarWnd)
        std::uint8_t showTurrets;  // 0x4E2 radar.show-turrets (RadarWnd)
        std::uint8_t showDistances;  // 0x4E3 radar.show-distances (RadarWnd)

        RadarWnd() = delete;
        RadarWnd(const RadarWnd&) = delete;
        RadarWnd& operator=(const RadarWnd&) = delete;

        static RadarWnd* At(std::uintptr_t address) { return reinterpret_cast<RadarWnd*>(address); }

        static constexpr std::int32_t WindowId = 0x11;  // radar.window-id (RadarWnd): the UI manager's id of the radar

        // radar.line-slide (RadarWnd), at the running build's address, esi the first 1, the rest on the stack: a distance line's slide in or out (a line record: its window at radar.line-window)
        static void SlideLine(const void* line, std::int32_t show) { EngineTypes::FunctionAt<void(__stdcall*)(const void*, std::int32_t)>(EngineTypes::Address::RadarWnd_SlideLine)(line, show); }
    };
#pragma pack(pop)

    static_assert(offsetof(RadarWnd, scanRadius) == 0x47C);
    static_assert(offsetof(RadarWnd, showNavPoints) == 0x4E0);
    static_assert(offsetof(RadarWnd, showVehicles) == 0x4E1);
    static_assert(offsetof(RadarWnd, showTurrets) == 0x4E2);
    static_assert(offsetof(RadarWnd, showDistances) == 0x4E3);
}
