// truxx/Server/Objects/PhysicBodies/CompoundVehiclePart.h
//
// The game's CompoundVehiclePart (hta.exe: truxx\Server\Objects\PhysicBodies\CompoundVehiclePart.cpp), a VehiclePart.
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
    struct CompoundVehiclePart : VehiclePart
    {

        CompoundVehiclePart() = delete;
        CompoundVehiclePart(const CompoundVehiclePart&) = delete;
        CompoundVehiclePart& operator=(const CompoundVehiclePart&) = delete;

        static CompoundVehiclePart* At(std::uintptr_t address) { return reinterpret_cast<CompoundVehiclePart*>(address); }
    };
#pragma pack(pop)

}
