// truxx/Server/Objects/Base/Health.h
//
// The game's Health (its source file not named in hta.exe: placed by its family (?)).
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
    struct Health
    {

        Health() = delete;
        Health(const Health&) = delete;
        Health& operator=(const Health&) = delete;

        static Health* At(std::uintptr_t address) { return reinterpret_cast<Health*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // inventory-ui.health-share (Health), at the running build's address: its value of its maximum, 0 for a maximum below 0.001
        float GetShare() { return EngineTypes::FunctionAt<float(__thiscall*)(Health*)>(EngineTypes::Address::Health_GetShare)(this); }
    };
#pragma pack(pop)

}
