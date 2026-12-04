// truxx/Server/Objects/Base/SlotTableSlot.h
//
// The game's SlotTableSlot (its source file not named in hta.exe: placed by its family (?)).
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
    struct SlotTableSlot
    {
        std::byte unknown0[0x8];
        std::int32_t nextInUse;  // 0x8 objects.slot-next-in-use (SlotTableSlot): index of the next slot in use, -1: none
        Obj* object;  // 0xC objects.slot-object-offset (SlotTableSlot)
        std::uint8_t inUse;  // 0x10 objects.slot-in-use-offset (SlotTableSlot)
        std::byte unknown11[0x3];
        std::int32_t generation;  // 0x14 objects.slot-generation-offset (SlotTableSlot): the generation of the id that holds it

        SlotTableSlot() = delete;
        SlotTableSlot(const SlotTableSlot&) = delete;
        SlotTableSlot& operator=(const SlotTableSlot&) = delete;

        static SlotTableSlot* At(std::uintptr_t address) { return reinterpret_cast<SlotTableSlot*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x18;  // objects.slot-size (SlotTableSlot)
    };
#pragma pack(pop)

    static_assert(offsetof(SlotTableSlot, nextInUse) == 0x8);
    static_assert(offsetof(SlotTableSlot, object) == 0xC);
    static_assert(offsetof(SlotTableSlot, inUse) == 0x10);
    static_assert(offsetof(SlotTableSlot, generation) == 0x14);
}
