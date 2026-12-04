// truxx/Server/Objects/Cabin.h
//
// The game's Cabin (hta.exe: truxx\Server\Objects\Cabin.cpp), a VehiclePart.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Cabin : VehiclePart
    {
        std::byte unknown2A0[0x30];
        float maxSpeed;  // 0x2D0 vehicle.cabin-max-speed (Cabin): m/s, with its affixes and gadgets
        float fuelConsumption;  // 0x2D4 vehicle.cabin-fuel-consumption (Cabin): the fuel burn's factor

        Cabin() = delete;
        Cabin(const Cabin&) = delete;
        Cabin& operator=(const Cabin&) = delete;

        static Cabin* At(std::uintptr_t address) { return reinterpret_cast<Cabin*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(Cabin, maxSpeed) == 0x2D0);
    static_assert(offsetof(Cabin, fuelConsumption) == 0x2D4);
}
