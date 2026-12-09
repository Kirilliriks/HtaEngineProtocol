// truxx/Server/Objects/Monsters/Boss02.h
//
// The game's Boss02 (hta.exe: truxx\Server\Objects\Monsters\Boss02.cpp), a ComplexPhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Boss02 : ComplexPhysicObj
    {
        std::byte unknown135[0x27];
        std::int32_t state;  // 0x15C boss.boss02-state (Boss02): its current state, an index into its prototype's States; NextState steps it

        Boss02() = delete;
        Boss02(const Boss02&) = delete;
        Boss02& operator=(const Boss02&) = delete;

        static Boss02* At(std::uintptr_t address) { return reinterpret_cast<Boss02*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(Boss02, state) == 0x15C);
}
