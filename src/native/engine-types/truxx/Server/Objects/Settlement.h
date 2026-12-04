// truxx/Server/Objects/Settlement.h
//
// The game's Settlement (hta.exe: truxx\Server\Objects\Settlement.cpp), a SimplePhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/SimplePhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Settlement : SimplePhysicObj
    {

        Settlement() = delete;
        Settlement(const Settlement&) = delete;
        Settlement& operator=(const Settlement&) = delete;

        static Settlement* At(std::uintptr_t address) { return reinterpret_cast<Settlement*>(address); }
    };
#pragma pack(pop)

}
