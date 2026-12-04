// core/Timer.h
//
// The game's Timer (its source file not named in hta.exe: placed by its family (?)).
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
    struct Timer
    {
        std::int32_t time;  // 0x0 timer.time (Timer): milliseconds, advanced by speed
        std::byte unknown4[0x34];
        float speed;  // 0x38 timer.speed (Timer): 1 normally, 0 while the application is paused

        Timer() = delete;
        Timer(const Timer&) = delete;
        Timer& operator=(const Timer&) = delete;

        static Timer* At(std::uintptr_t address) { return reinterpret_cast<Timer*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Timer, time) == 0x0);
    static_assert(offsetof(Timer, speed) == 0x38);
}
