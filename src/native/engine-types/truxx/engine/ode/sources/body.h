// truxx/engine/ode/sources/body.h
//
// The game's dxBody (its source file not named in hta.exe: placed by its family (?)).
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
    struct PhysicObj;

#pragma pack(push, 1)
    struct dxBody
    {
        std::byte unknown0[0xC];
        PhysicObj* owner;  // 0xC physic-body.owner (dxBody): the PhysicObj it belongs to

        dxBody() = delete;
        dxBody(const dxBody&) = delete;
        dxBody& operator=(const dxBody&) = delete;

        static dxBody* At(std::uintptr_t address) { return reinterpret_cast<dxBody*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // physic-body.disable (dxBody), at the running build's address: asleep: out of the steps until something awake touches it (the enabled-changed callback tells its owner)
        void Disable() { EngineTypes::FunctionAt<void(__thiscall*)(dxBody*)>(EngineTypes::Address::dxBody_Disable)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(dxBody, owner) == 0xC);
}
