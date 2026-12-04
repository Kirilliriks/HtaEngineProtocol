// truxx/Server/Objects/Base/FloatProperty.h
//
// The game's FloatProperty (its source file not named in hta.exe: placed by its family (?)).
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
    struct FloatProperty
    {

        FloatProperty() = delete;
        FloatProperty(const FloatProperty&) = delete;
        FloatProperty& operator=(const FloatProperty&) = delete;

        static FloatProperty* At(std::uintptr_t address) { return reinterpret_cast<FloatProperty*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // workshop.set-float-property (FloatProperty), at the running build's address: the value, its listeners told
        void Set(float value) { EngineTypes::FunctionAt<void(__thiscall*)(FloatProperty*, float)>(EngineTypes::Address::FloatProperty_Set)(this, value); }
    };
#pragma pack(pop)

}
