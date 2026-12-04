// stdvector.h
//
// The game's StdVector (its source file not named in hta.exe: placed by its family (?)).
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
    struct StdVector
    {
        std::byte unknown0[0x4];
        std::byte* first;  // 0x4 vector.first (StdVector)
        std::byte* last;  // 0x8 vector.last (StdVector): past the last element
        std::byte* end;  // 0xC vector.end (StdVector): past its memory

        StdVector() = delete;
        StdVector(const StdVector&) = delete;
        StdVector& operator=(const StdVector&) = delete;

        static StdVector* At(std::uintptr_t address) { return reinterpret_cast<StdVector*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x10;  // vector.bytes (StdVector)

        // inventory-ui.free-id-vector (StdVector), at the running build's address: a std::vector<int>'s Tidy: its memory freed (the engine's allocator), the vector zeroed
        void FreeInts() { EngineTypes::FunctionAt<void(__thiscall*)(StdVector*)>(EngineTypes::Address::StdVector_FreeInts)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(StdVector, first) == 0x4);
    static_assert(offsetof(StdVector, last) == 0x8);
    static_assert(offsetof(StdVector, end) == 0xC);
}
