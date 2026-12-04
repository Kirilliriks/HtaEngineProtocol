// truxx/engine/Cinematic.h
//
// The game's Cinematic (hta.exe: truxx\engine\Cinematic.cpp).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Cinematic
    {
        std::byte unknown0[0x3C];
        std::int32_t state;  // 0x3C cinematic.state (Cinematic): the phase, 0..4
        std::byte unknown40[0x38];
        std::int32_t pathsQueued;  // 0x78 cinematic.path (Cinematic): the camera paths queued after the playing one
        std::byte unknown7C[0x20];
        std::int32_t playing;  // 0x9C cinematic.playing (Cinematic): not 0 while a camera path plays (Lua InPlay)

        Cinematic() = delete;
        Cinematic(const Cinematic&) = delete;
        Cinematic& operator=(const Cinematic&) = delete;

        static Cinematic* At(std::uintptr_t address) { return reinterpret_cast<Cinematic*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t ItemFadeOut = 0x3;  // cinematic.item-fade-out (Cinematic): GetItemTime's which of the fade-out time

        // cinematic.item-time (Cinematic), at the running build's address: the playing camera item's time of a kind (ItemFadeOut: its fade-out)
        float GetItemTime(std::int32_t which) { return EngineTypes::FunctionAt<float(__thiscall*)(Cinematic*, std::int32_t)>(EngineTypes::Address::Cinematic_GetItemTime)(this, which); }
        // cinematic.path-time-left (Cinematic), at the running build's address: the playing camera path's time left, -1 when none plays
        float GetPathTimeLeft() { return EngineTypes::FunctionAt<float(__thiscall*)(Cinematic*)>(EngineTypes::Address::Cinematic_GetPathTimeLeft)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Cinematic, state) == 0x3C);
    static_assert(offsetof(Cinematic, pathsQueued) == 0x78);
    static_assert(offsetof(Cinematic, playing) == 0x9C);
}
