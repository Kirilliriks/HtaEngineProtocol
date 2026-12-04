// truxx/Server/Objects/Base/SlotTable.h
//
// The game's SlotTable (its source file not named in hta.exe: placed by its family (?)).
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
    struct SlotTable
    {
        std::byte unknown0[0x4];
        std::byte* slots;  // 0x4 objects.table-slots-offset (SlotTable): SlotTableSlot records of SlotTableSlot::Size bytes, by index
        std::byte unknown8[0x1C];
        std::int32_t firstInUse;  // 0x24 objects.table-first-in-use (SlotTable): index of the first slot in use, -1: none

        SlotTable() = delete;
        SlotTable(const SlotTable&) = delete;
        SlotTable& operator=(const SlotTable&) = delete;

        static SlotTable* At(std::uintptr_t address) { return reinterpret_cast<SlotTable*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t IndexMask = 0x3FFF;  // objects.slot-index-mask (SlotTable): an id's slot index: id & IndexMask
        static constexpr std::uint32_t GenerationShift = 0xE;  // objects.generation-shift (SlotTable): an id's generation: id >> GenerationShift
    };
#pragma pack(pop)

    static_assert(offsetof(SlotTable, slots) == 0x4);
    static_assert(offsetof(SlotTable, firstInUse) == 0x24);
}
