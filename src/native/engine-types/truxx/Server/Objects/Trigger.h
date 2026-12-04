// truxx/Server/Objects/Trigger.h
//
// The game's Trigger (hta.exe: truxx\Server\Objects\Trigger.cpp), a Obj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Obj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct TriggerVariableNode;

#pragma pack(push, 1)
    struct Trigger : Obj
    {
        std::byte unknown78[0x4C];
        TriggerVariableNode* variables;  // 0xC4 trigger.variables-head (Trigger): head node of its variables' map (name -> AIParam)
        std::byte unknownC8[0x4];
        std::int32_t state;  // 0xCC trigger.state (Trigger): 0 waiting, 1 fired (its script runs on the next update), 2 deactivated
        std::byte unknownD0[0x8];
        float timePeriod;  // 0xD8 trigger.time-period (Trigger): its GE_TIME_PERIOD's timeout, seconds
        std::int32_t framesPassed;  // 0xDC trigger.frames-passed (Trigger): its GE_FRAMES_PASSED's count
        std::byte unknownE0[0x10];
        std::uint8_t hasScript;  // 0xF0 trigger.has-script (Trigger): its script compiled
        std::byte unknownF1[0x13];
        std::int32_t* notedObjectsBegin;  // 0x104 trigger.noted-objects-begin (Trigger)
        std::int32_t* notedObjectsEnd;  // 0x108 trigger.noted-objects-end (Trigger)
        std::byte unknown10C[0x8];
        std::byte* eventsBegin;  // 0x114 trigger.events-begin (Trigger): its first event record (EventSize bytes each)
        std::byte* eventsEnd;  // 0x118 trigger.events-end (Trigger)
        std::byte unknown11C[0x4];
        std::int32_t firedEvent;  // 0x120 trigger.fired-event (Trigger): the id of the game event that fired it last
        const char* callObjectName;  // 0x124 trigger.call-object-name (Trigger): the name of the last firing event's object (an engine string, its char* first)
        std::byte unknown128[0xC];
        std::uint8_t updated;  // 0x134 trigger.updated (Trigger): set by its first update with a frame time above 0.001 s

        Trigger() = delete;
        Trigger(const Trigger&) = delete;
        Trigger& operator=(const Trigger&) = delete;

        static Trigger* At(std::uintptr_t address) { return reinterpret_cast<Trigger*>(address); }

        static constexpr std::uint32_t EventSize = 0x10;  // trigger.event-size (Trigger)
        static constexpr std::uint32_t EventObjectName = 0x4;  // trigger.event-object-name (Trigger): an event record's engine string (char* first): its object's name
    };
#pragma pack(pop)

    static_assert(offsetof(Trigger, variables) == 0xC4);
    static_assert(offsetof(Trigger, state) == 0xCC);
    static_assert(offsetof(Trigger, timePeriod) == 0xD8);
    static_assert(offsetof(Trigger, framesPassed) == 0xDC);
    static_assert(offsetof(Trigger, hasScript) == 0xF0);
    static_assert(offsetof(Trigger, notedObjectsBegin) == 0x104);
    static_assert(offsetof(Trigger, notedObjectsEnd) == 0x108);
    static_assert(offsetof(Trigger, eventsBegin) == 0x114);
    static_assert(offsetof(Trigger, eventsEnd) == 0x118);
    static_assert(offsetof(Trigger, firedEvent) == 0x120);
    static_assert(offsetof(Trigger, callObjectName) == 0x124);
    static_assert(offsetof(Trigger, updated) == 0x134);
}
