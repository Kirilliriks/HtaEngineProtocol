// truxx/Server/Objects/PhysicBodies/Geoms/Geom.h
//
// The game's Geom (hta.exe: truxx\Server\Objects\PhysicBodies\Geoms\Geom.cpp).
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
    struct dxGeom;

#pragma pack(push, 1)
    struct Geom
    {
        std::byte unknown0[0x4];
        dxGeom* handle;  // 0x4 collisions.geom-handle (Geom): its geom of the physics library (a PhysicBody's owner change sets its data and body through it, 0x00619840)
        std::byte unknown8[0x10];
        Geom* inner;  // 0x18 gun.geom-holder (Geom): the geom it holds: a bullet's body's first geom holds its ray ([gun] bullet-set-ray-length); which kinds of Geom have it (?)

        Geom() = delete;
        Geom(const Geom&) = delete;
        Geom& operator=(const Geom&) = delete;

        static Geom* At(std::uintptr_t address) { return reinterpret_cast<Geom*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Geom, handle) == 0x4);
    static_assert(offsetof(Geom, inner) == 0x18);
}
