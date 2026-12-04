// truxx/Server/Objects/Guns/CompoundGun.h
//
// The game's CompoundGun (hta.exe: truxx\Server\Objects\Guns\CompoundGun.cpp), a CompoundVehiclePart.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/PhysicBodies/CompoundVehiclePart.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct CompoundGunNode;

#pragma pack(push, 1)
    struct CompoundGun : CompoundVehiclePart
    {
        std::byte unknown2A0[0x2C];
        CompoundGunNode* guns;  // 0x2CC gun.compound-guns (CompoundGun): head node of its guns' tree (no Gun: its parent is CompoundVehiclePart)

        CompoundGun() = delete;
        CompoundGun(const CompoundGun&) = delete;
        CompoundGun& operator=(const CompoundGun&) = delete;

        static CompoundGun* At(std::uintptr_t address) { return reinterpret_cast<CompoundGun*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(CompoundGun, guns) == 0x2CC);
}
