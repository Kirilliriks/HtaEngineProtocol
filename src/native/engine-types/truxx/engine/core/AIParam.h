// truxx/engine/core/AIParam.h
//
// The game's AIParam (hta.exe: truxx\engine\core\AIParam.cpp).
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
#pragma pack(push, 1)
    struct AIParam
    {
        std::byte unknown0[0x10];
        std::int32_t type;  // 0x10 ai-param.type (AIParam): what it holds: 5 a vector, 6 / 7 a string, ...

        AIParam() = delete;
        AIParam(const AIParam&) = delete;
        AIParam& operator=(const AIParam&) = delete;

        static AIParam* At(std::uintptr_t address) { return reinterpret_cast<AIParam*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x1C;  // ui.ai-param-size (AIParam)

        // ui.ai-param-set-int (AIParam), at the running build's address: its old content cleared, then the int
        AIParam* SetInt(const std::int32_t* value) { return EngineTypes::FunctionAt<AIParam*(__thiscall*)(AIParam*, const std::int32_t*)>(EngineTypes::Address::AIParam_SetInt)(this, value); }
        // ui.ai-param-clear (AIParam), at the running build's address: what it holds freed, by its type
        void Clear() { EngineTypes::FunctionAt<void(__thiscall*)(AIParam*)>(EngineTypes::Address::AIParam_Clear)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(AIParam, type) == 0x10);
}
