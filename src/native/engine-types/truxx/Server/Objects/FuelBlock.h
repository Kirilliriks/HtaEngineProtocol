// truxx/Server/Objects/FuelBlock.h
//
// The game's FuelBlock (its source file not named in hta.exe: placed by its family (?)).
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
#pragma pack(push, 1)
    struct FuelBlock
    {

        FuelBlock() = delete;
        FuelBlock(const FuelBlock&) = delete;
        FuelBlock& operator=(const FuelBlock&) = delete;

        static FuelBlock* At(std::uintptr_t address) { return reinterpret_cast<FuelBlock*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // chassis.add-to-property (FuelBlock), at the running build's address: its value plus amount times its scale, through its checker when it has one (the fuel burn subtracts)
        void AddToProperty(float amount) { EngineTypes::FunctionAt<void(__thiscall*)(FuelBlock*, float)>(EngineTypes::Address::FuelBlock_AddToProperty)(this, amount); }
    };
#pragma pack(pop)

}
