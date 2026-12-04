// truxx/engine/impulses/gameimpulse.h
//
// The game's GameImpulse (hta.exe: truxx\engine\impulses\gameimpulse.cpp).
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
    struct ImpulseStateNode;

#pragma pack(push, 1)
    struct GameImpulse
    {
        std::byte unknown0[0x54];
        ImpulseStateNode* statesHead;  // 0x54 game-impulse.states-map-head (GameImpulse): the impulses' states, std::map<int, state>: its head node

        GameImpulse() = delete;
        GameImpulse(const GameImpulse&) = delete;
        GameImpulse& operator=(const GameImpulse&) = delete;

        static GameImpulse* At(std::uintptr_t address) { return reinterpret_cast<GameImpulse*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t KeyDownEvent = 0x7;  // game-impulse.event-type-key-down (GameImpulse): an input event's type (game-impulse.event-type): a key goes down
        static constexpr std::int32_t KeyUpEvent = 0x8;  // game-impulse.event-type-key-up (GameImpulse): a key goes up
        static constexpr std::int32_t LeftButtonEvent = 0xA;  // game-impulse.event-type-left-button (GameImpulse): the left mouse button (the right one's is the next)
        static constexpr std::int32_t MiddleButtonEvent = 0xC;  // game-impulse.event-type-middle-button (GameImpulse): the middle mouse button
        static constexpr std::int32_t WheelEvent = 0xF;  // game-impulse.event-type-wheel (GameImpulse): the mouse wheel

        // function table +0x60, inventory-ui.impulse-key-text-function (GameImpulse): the impulse's key as text into out (an engine string), returned
        void* GetKeyText(void* out, std::int32_t impulse) { return EngineTypes::Virtual<void*(__thiscall*)(GameImpulse*, void*, std::int32_t)>(this, 0x60)(this, out, impulse); }
    };
#pragma pack(pop)

    static_assert(offsetof(GameImpulse, statesHead) == 0x54);
}
