// core/ConsoleVariable.h
//
// The game's ConsoleVariable (its source file not named in hta.exe: placed by its family (?)).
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
    struct ConsoleVariable
    {
        std::byte unknown0[0xC];
        std::int32_t type;  // 0xC memory.console-variable-type (ConsoleVariable): FloatType, FlagType (the value a byte), else an int
        std::byte unknown10[0x4];
        std::byte value[4];  // 0x14 memory.console-variable-value (ConsoleVariable): a float, a byte or an int32 by its type

        ConsoleVariable() = delete;
        ConsoleVariable(const ConsoleVariable&) = delete;
        ConsoleVariable& operator=(const ConsoleVariable&) = delete;

        static ConsoleVariable* At(std::uintptr_t address) { return reinterpret_cast<ConsoleVariable*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t FloatType = 0x2;  // memory.console-variable-float-type (ConsoleVariable): type: the value is a float
        static constexpr std::int32_t FlagType = 0x3;  // memory.console-variable-flag-type (ConsoleVariable): type: the value is a byte
    };
#pragma pack(pop)

    static_assert(offsetof(ConsoleVariable, type) == 0xC);
    static_assert(offsetof(ConsoleVariable, value) == 0x14);
}
