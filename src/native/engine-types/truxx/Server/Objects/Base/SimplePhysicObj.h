// truxx/Server/Objects/Base/SimplePhysicObj.h
//
// The game's SimplePhysicObj (hta.exe: truxx\Server\Objects\Base\SimplePhysicObj.cpp), a PhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct PhysicBody;

#pragma pack(push, 1)
    struct SimplePhysicObj : PhysicObj
    {
        PhysicBody* body;  // 0x120 gun.bullet-body (SimplePhysicObj): its physics body (its LoadFromXml / SaveToXml: the PhysicBody node)
        std::byte unknown124[0x14];
        std::uint8_t deadTimerOn;  // 0x138 physic-obj.dead-timer-on (SimplePhysicObj)
        std::byte unknown139[0x3];
        float deadTimer;  // 0x13C physic-obj.dead-timer (SimplePhysicObj): seconds left (saved as DeadTimer)
        std::uint8_t deadTimerUnseen;  // 0x140 physic-obj.dead-timer-unseen (SimplePhysicObj): removed only on a frame its model was not drawn in (saved as TestVisibility)

        SimplePhysicObj() = delete;
        SimplePhysicObj(const SimplePhysicObj&) = delete;
        SimplePhysicObj& operator=(const SimplePhysicObj&) = delete;

        static SimplePhysicObj* At(std::uintptr_t address) { return reinterpret_cast<SimplePhysicObj*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(SimplePhysicObj, body) == 0x120);
    static_assert(offsetof(SimplePhysicObj, deadTimerOn) == 0x138);
    static_assert(offsetof(SimplePhysicObj, deadTimer) == 0x13C);
    static_assert(offsetof(SimplePhysicObj, deadTimerUnseen) == 0x140);
}
