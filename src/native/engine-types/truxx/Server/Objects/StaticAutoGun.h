// truxx/Server/Objects/StaticAutoGun.h
//
// The game's StaticAutoGun (hta.exe: truxx\Server\Objects\StaticAutoGun.cpp), a ComplexPhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct StaticAutoGun : ComplexPhysicObj
    {
        std::byte unknown135[0x87];
        float health;  // 0x1BC static-auto-gun.health (StaticAutoGun)
        std::byte unknown1C0[0x18];
        float healthMinimum;  // 0x1D8 static-auto-gun.health-minimum (StaticAutoGun): 0; it dies at it
        std::byte unknown1DC[0x10C];
        std::int32_t target;  // 0x2E8 static-auto-gun.target (StaticAutoGun): the object id it aims at, -1: none

        StaticAutoGun() = delete;
        StaticAutoGun(const StaticAutoGun&) = delete;
        StaticAutoGun& operator=(const StaticAutoGun&) = delete;

        static StaticAutoGun* At(std::uintptr_t address) { return reinterpret_cast<StaticAutoGun*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(StaticAutoGun, health) == 0x1BC);
    static_assert(offsetof(StaticAutoGun, healthMinimum) == 0x1D8);
    static_assert(offsetof(StaticAutoGun, target) == 0x2E8);
}
