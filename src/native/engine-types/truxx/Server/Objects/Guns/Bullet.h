// truxx/Server/Objects/Guns/Bullet.h
//
// The game's Bullet (hta.exe: truxx\Server\Objects\Guns\Bullet.cpp), a Shell.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Shell.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Bullet : Shell
    {

        Bullet() = delete;
        Bullet(const Bullet&) = delete;
        Bullet& operator=(const Bullet&) = delete;

        static Bullet* At(std::uintptr_t address) { return reinterpret_cast<Bullet*>(address); }

        // function table +0x120, gun.bullet-function-set-direction (Bullet): its ray's direction
        void SetDirection(const float* direction) { EngineTypes::Virtual<void(__thiscall*)(Bullet*, const float*)>(this, 0x120)(this, direction); }
    };
#pragma pack(pop)

}
