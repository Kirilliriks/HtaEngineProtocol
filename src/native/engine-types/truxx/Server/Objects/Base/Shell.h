// truxx/Server/Objects/Base/Shell.h
//
// The game's Shell (hta.exe: truxx\Server\Objects\Base\Shell.cpp), a SimplePhysicObj.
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
    struct Shell : SimplePhysicObj
    {

        Shell() = delete;
        Shell(const Shell&) = delete;
        Shell& operator=(const Shell&) = delete;

        static Shell* At(std::uintptr_t address) { return reinterpret_cast<Shell*>(address); }
    };
#pragma pack(pop)

}
