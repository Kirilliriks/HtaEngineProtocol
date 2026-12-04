// truxx/Server/Objects/Guns/BulletLauncher.h
//
// The game's BulletLauncher (hta.exe: truxx\Server\Objects\Guns\BulletLauncher.cpp), a Gun.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Guns/Gun.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct BulletLauncher : Gun
    {
        std::byte unknown324[0xC];
        std::uint32_t bulletsPerShot;  // 0x330 gun.bullets-per-shot (BulletLauncher): the rays one shot fires
        float groupingAngle;  // 0x334 gun.grouping-angle (BulletLauncher): the spread cone's half angle, radians

        BulletLauncher() = delete;
        BulletLauncher(const BulletLauncher&) = delete;
        BulletLauncher& operator=(const BulletLauncher&) = delete;

        static BulletLauncher* At(std::uintptr_t address) { return reinterpret_cast<BulletLauncher*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(BulletLauncher, bulletsPerShot) == 0x330);
    static_assert(offsetof(BulletLauncher, groupingAngle) == 0x334);
}
