// truxx/Server/Modifier.h
//
// The game's Modifier (hta.exe: truxx\Server\Modifier.cpp).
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
    struct Modifier
    {
        std::byte unknown0[0xC];
        std::byte name[12];  // 0xC modifier.name (Modifier): a String (stringm3d.h): the property it changes, "hp", "fuel", ...

        Modifier() = delete;
        Modifier(const Modifier&) = delete;
        Modifier& operator=(const Modifier&) = delete;

        static Modifier* At(std::uintptr_t address) { return reinterpret_cast<Modifier*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Modifier, name) == 0xC);
}
