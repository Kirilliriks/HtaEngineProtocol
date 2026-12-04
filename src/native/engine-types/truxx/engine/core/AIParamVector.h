// truxx/engine/core/AIParamVector.h
//
// The game's AIParamVector (its source file not named in hta.exe: placed by its family (?)), a StdVector.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "stdvector.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct AIParam;

#pragma pack(push, 1)
    struct AIParamVector : StdVector
    {

        AIParamVector() = delete;
        AIParamVector(const AIParamVector&) = delete;
        AIParamVector& operator=(const AIParamVector&) = delete;

        static AIParamVector* At(std::uintptr_t address) { return reinterpret_cast<AIParamVector*>(address); }

        // ui.ai-params-push-back (AIParamVector), at the running build's address: std::vector<AIParam>::push_back: a copy appended
        void PushBack(const AIParam* parameter) { EngineTypes::FunctionAt<void(__thiscall*)(AIParamVector*, const AIParam*)>(EngineTypes::Address::AIParamVector_PushBack)(this, parameter); }
        // ui.ai-params-free (AIParamVector), at the running build's address: each parameter cleared, the buffer freed, the vector zeroed
        void Tidy() { EngineTypes::FunctionAt<void(__thiscall*)(AIParamVector*)>(EngineTypes::Address::AIParamVector_Tidy)(this); }
    };
#pragma pack(pop)

}
