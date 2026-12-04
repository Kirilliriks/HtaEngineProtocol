// truxx/engine/script/sArgStack.h
//
// The game's sArgStack (its source file not named in hta.exe: placed by its family (?)).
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
    struct sArgStack
    {

        sArgStack() = delete;
        sArgStack(const sArgStack&) = delete;
        sArgStack& operator=(const sArgStack&) = delete;

        static sArgStack* At(std::uintptr_t address) { return reinterpret_cast<sArgStack*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x4, lua.argument-stack-get-bool (sArgStack)
        bool GetBool(std::int32_t index) { return EngineTypes::Virtual<bool(__thiscall*)(sArgStack*, std::int32_t)>(this, 0x4)(this, index); }
        // function table +0x8, lua.argument-stack-get-object (sArgStack): the object argument checked against the class name
        Obj* GetObj(std::int32_t index, const char* className) { return EngineTypes::Virtual<Obj*(__thiscall*)(sArgStack*, std::int32_t, const char*)>(this, 0x8)(this, index, className); }
        // function table +0xC, lua.argument-stack-get-int (sArgStack)
        std::int32_t GetInt(std::int32_t index) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(sArgStack*, std::int32_t)>(this, 0xC)(this, index); }
        // function table +0x10, lua.argument-stack-get-float (sArgStack)
        float GetFloat(std::int32_t index) { return EngineTypes::Virtual<float(__thiscall*)(sArgStack*, std::int32_t)>(this, 0x10)(this, index); }
        // function table +0x14, lua.argument-stack-get-string (sArgStack)
        const char* GetString(std::int32_t index) { return EngineTypes::Virtual<const char*(__thiscall*)(sArgStack*, std::int32_t)>(this, 0x14)(this, index); }
        // function table +0x18, lua.argument-stack-get-vector (sArgStack): a Vector3
        const float* GetVector(std::int32_t index) { return EngineTypes::Virtual<const float*(__thiscall*)(sArgStack*, std::int32_t)>(this, 0x18)(this, index); }
    };
#pragma pack(pop)

}
