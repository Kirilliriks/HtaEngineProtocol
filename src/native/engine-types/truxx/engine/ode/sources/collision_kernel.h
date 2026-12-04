// truxx/engine/ode/sources/collision_kernel.h
//
// The game's dxGeom (its source file not named in hta.exe: placed by its family (?)).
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
    struct Obj;

#pragma pack(push, 1)
    struct dxGeom
    {
        std::byte unknown0[0xC];
        Obj* data;  // 0xC collisions.geom-data (dxGeom): the object it belongs to, a PhysicBody or a PhysicObj (dGeomGetData, 0x00600630)
        std::byte unknown10[0x18];
        dxGeom* space;  // 0x28 collisions.geom-space (dxGeom): the space it lies in (dGeomGetSpace, 0x00600850)

        dxGeom() = delete;
        dxGeom(const dxGeom&) = delete;
        dxGeom& operator=(const dxGeom&) = delete;

        static dxGeom* At(std::uintptr_t address) { return reinterpret_cast<dxGeom*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // collisions.geom-is-enabled (dxGeom), at the running build's address: the near callback takes no pair with a disabled geom
        bool IsEnabled() { return EngineTypes::FunctionAt<bool(__thiscall*)(dxGeom*)>(EngineTypes::Address::dxGeom_IsEnabled)(this); }
        // collisions.geom-is-space (dxGeom), at the running build's address: 1: it is a space (a pair with one the near callback collides on down, not as a contact)
        std::int32_t IsSpace() { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(dxGeom*)>(EngineTypes::Address::dxGeom_IsSpace)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(dxGeom, data) == 0xC);
    static_assert(offsetof(dxGeom, space) == 0x28);
}
