// truxx/engine/impulses/ImpulseEvent.h
//
// The game's ImpulseEvent (its source file not named in hta.exe: placed by its family (?)).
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
    struct ImpulseEvent
    {
        std::int32_t impulse;  // 0x0 game-impulse.impulse-event-impulse (ImpulseEvent)
        std::uint8_t on;  // 0x4 game-impulse.impulse-event-on (ImpulseEvent)

        ImpulseEvent() = delete;
        ImpulseEvent(const ImpulseEvent&) = delete;
        ImpulseEvent& operator=(const ImpulseEvent&) = delete;

        static ImpulseEvent* At(std::uintptr_t address) { return reinterpret_cast<ImpulseEvent*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ImpulseEvent, impulse) == 0x0);
    static_assert(offsetof(ImpulseEvent, on) == 0x4);
}
