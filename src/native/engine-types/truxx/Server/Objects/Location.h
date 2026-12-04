// truxx/Server/Objects/Location.h
//
// The game's Location (hta.exe: truxx\Server\Objects\Location.cpp), a SimplePhysicObj.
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
    struct Location : SimplePhysicObj
    {
        std::byte unknown141[0x10B];
        const char* passageAddress;  // 0x24C location.passage-address (Location): an exit's "<map> <arrival>" (a string object, its char* first)
        std::byte unknown250[0xC];
        const char* exitLocation;  // 0x25C location.exit-location (Location): an arrival's exit (a string object, its char* first)

        Location() = delete;
        Location(const Location&) = delete;
        Location& operator=(const Location&) = delete;

        static Location* At(std::uintptr_t address) { return reinterpret_cast<Location*>(address); }

        // location.contains-object (Location), at the running build's address: the object is inside it
        bool ContainsObject(std::int32_t objectId) { return EngineTypes::FunctionAt<bool(__thiscall*)(Location*, std::int32_t)>(EngineTypes::Address::Location_ContainsObject)(this, objectId); }
    };
#pragma pack(pop)

    static_assert(offsetof(Location, passageAddress) == 0x24C);
    static_assert(offsetof(Location, exitLocation) == 0x25C);
}
