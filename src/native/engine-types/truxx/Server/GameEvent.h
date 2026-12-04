// truxx/Server/GameEvent.h
//
// The game's GameEvent (its source file not named in hta.exe: placed by its family (?)).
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
    struct GameEvent
    {
        std::byte unknown0[0x8];
        std::int32_t objectId;  // 0x8 town.cinematic-end-event-object (GameEvent): the object it tells of ([hooks] town-cinematic-end reads only this of it)

        GameEvent() = delete;
        GameEvent(const GameEvent&) = delete;
        GameEvent& operator=(const GameEvent&) = delete;

        static GameEvent* At(std::uintptr_t address) { return reinterpret_cast<GameEvent*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(GameEvent, objectId) == 0x8);
}
