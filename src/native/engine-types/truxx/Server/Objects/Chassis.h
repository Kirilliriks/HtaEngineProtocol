// truxx/Server/Objects/Chassis.h
//
// The game's Chassis (hta.exe: truxx\Server\Objects\Chassis.cpp), a VehiclePart.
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
    struct Chassis : VehiclePart
    {
        std::byte unknown2A0[0x80];
        std::byte vehicleHealthProperty;  // 0x320 workshop.chassis-health-property (Chassis): the vehicle's health property, a FloatProperty (take its address)
        std::byte unknown321[0x17];
        float health;  // 0x338 chassis.health (Chassis): saved as Health
        std::byte unknown33C[0x34];
        float maxHealth;  // 0x370 chassis.max-health (Chassis)
        std::byte unknown374[0x84];
        std::byte vehicleFuelProperty;  // 0x3F8 workshop.chassis-fuel-property (Chassis): the vehicle's fuel property, a FloatProperty (take its address)
        std::byte unknown3F9[0x17];
        float fuel;  // 0x410 chassis.fuel (Chassis): saved as Fuel
        std::byte unknown414[0x34];
        float maxFuel;  // 0x448 chassis.max-fuel (Chassis)

        Chassis() = delete;
        Chassis(const Chassis&) = delete;
        Chassis& operator=(const Chassis&) = delete;

        static Chassis* At(std::uintptr_t address) { return reinterpret_cast<Chassis*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(Chassis, vehicleHealthProperty) == 0x320);
    static_assert(offsetof(Chassis, health) == 0x338);
    static_assert(offsetof(Chassis, maxHealth) == 0x370);
    static_assert(offsetof(Chassis, vehicleFuelProperty) == 0x3F8);
    static_assert(offsetof(Chassis, fuel) == 0x410);
    static_assert(offsetof(Chassis, maxFuel) == 0x448);
}
