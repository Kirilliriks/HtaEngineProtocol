// Radar.h
//
// The radar in the corner of the screen (RadarWnd, user interface window 0x11, the scripts'
// global "Radar"). What it shows is set by the level scripts through its Lua methods
// AllowNavPoints, AllowVehicles, AllowTurrets, AllowDistances and SetScanRadius (dialoghelpers.lua
// SetRadarUpgrade calls them for an upgrade of the radar). Those five are patched to raise
// RadarChangedEvent after the call.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace Engine
{
    class Radar
    {
    public:
        Radar() = delete;

        static bool Install(std::string& errorMessage);

    private:
        static constexpr std::size_t MethodCount = 5;

        // int __thiscall (sArgStack& arguments) - a Lua method of the radar
        using MethodFunction = int(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);

        template <std::size_t Method>
        static int __fastcall MethodHook(std::uintptr_t arguments, std::uintptr_t unused);

        static inline std::array<MethodFunction, MethodCount> originalMethods{};
    };
}
