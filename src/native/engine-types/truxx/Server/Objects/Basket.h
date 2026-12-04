// truxx/Server/Objects/Basket.h
//
// The game's Basket (hta.exe: truxx\Server\Objects\Basket.cpp), a VehiclePart.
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
    struct Basket : VehiclePart
    {

        Basket() = delete;
        Basket(const Basket&) = delete;
        Basket& operator=(const Basket&) = delete;

        static Basket* At(std::uintptr_t address) { return reinterpret_cast<Basket*>(address); }
    };
#pragma pack(pop)

}
