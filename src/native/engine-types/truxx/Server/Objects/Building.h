// truxx/Server/Objects/Building.h
//
// The game's Building (hta.exe: truxx\Server\Objects\Building.cpp), a Obj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Obj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Building : Obj
    {

        Building() = delete;
        Building(const Building&) = delete;
        Building& operator=(const Building&) = delete;

        static Building* At(std::uintptr_t address) { return reinterpret_cast<Building*>(address); }
    };
#pragma pack(pop)

}
