// truxx/Server/Objects/ParticleSplinter.h
//
// The game's ParticleSplinter (hta.exe: truxx\Server\Objects\ParticleSplinter.cpp), a DummyObject.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/DummyObject.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct ParticleSplinter : DummyObject
    {

        ParticleSplinter() = delete;
        ParticleSplinter(const ParticleSplinter&) = delete;
        ParticleSplinter& operator=(const ParticleSplinter&) = delete;

        static ParticleSplinter* At(std::uintptr_t address) { return reinterpret_cast<ParticleSplinter*>(address); }

        // particle-splinter.ground-scale-variable, the global at the running build's address: a position's metres to LandscapeCollision::GroundHeight's column and row
        static float& GroundScale() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::ParticleSplinter_GroundScale); }
        // particle-splinter.buried-depth-variable, the global at the running build's address: metres under the ground at which a piece removes itself
        static float& BuriedDepth() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::ParticleSplinter_BuriedDepth); }
    };
#pragma pack(pop)

}
