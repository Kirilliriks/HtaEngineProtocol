// truxx/engine/scene/servers/AnimatedModelItemList.h
//
// The game's AnimatedModelItemList (its source file not named in hta.exe: placed by its family (?)).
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
    struct AnimatedModelItem;

#pragma pack(push, 1)
    struct AnimatedModelItemList
    {
        std::byte unknown0[0x4];
        std::byte* begin;  // 0x4 animated-models.item-list-begin (AnimatedModelItemList): a std::vector of AnimatedModelItem::Size bytes each
        std::byte* end;  // 0x8 animated-models.item-list-end (AnimatedModelItemList)
        std::byte* capacity;  // 0xC animated-models.item-list-capacity (AnimatedModelItemList): the end of its memory

        AnimatedModelItemList() = delete;
        AnimatedModelItemList(const AnimatedModelItemList&) = delete;
        AnimatedModelItemList& operator=(const AnimatedModelItemList&) = delete;

        static AnimatedModelItemList* At(std::uintptr_t address) { return reinterpret_cast<AnimatedModelItemList*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // animated-models.push-item (AnimatedModelItemList), at the running build's address: a copy of the item appended
        void PushBack(const AnimatedModelItem* item) { EngineTypes::FunctionAt<void(__thiscall*)(AnimatedModelItemList*, const AnimatedModelItem*)>(EngineTypes::Address::AnimatedModelItemList_PushBack)(this, item); }
    };
#pragma pack(pop)

    static_assert(offsetof(AnimatedModelItemList, begin) == 0x4);
    static_assert(offsetof(AnimatedModelItemList, end) == 0x8);
    static_assert(offsetof(AnimatedModelItemList, capacity) == 0xC);
}
