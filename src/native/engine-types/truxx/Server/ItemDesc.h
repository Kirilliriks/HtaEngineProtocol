// truxx/Server/ItemDesc.h
//
// The game's ItemDesc (its source file not named in hta.exe: placed by its family (?)).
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
    struct ItemDesc
    {
        std::int32_t prototypeId;  // 0x0 inventory-ui.item-desc-prototype-id (ItemDesc): wares (kind 0): their prototype
        std::int32_t objectId;  // 0x4 inventory-ui.item-desc-object-id (ItemDesc): an object (kind 1): its id
        std::int32_t count;  // 0x8 inventory-ui.item-desc-count (ItemDesc): wares: their amount (an object is one)
        std::int32_t kind;  // 0xC inventory-ui.item-desc-kind (ItemDesc): 0 wares, 1 an object
        std::byte unknown10[0x4];
        std::int32_t place[2];  // 0x14 repository.item-desc-place (ItemDesc): its place in the grid, -1 -1: none

        ItemDesc() = delete;
        ItemDesc(const ItemDesc&) = delete;
        ItemDesc& operator=(const ItemDesc&) = delete;

        static ItemDesc* At(std::uintptr_t address) { return reinterpret_cast<ItemDesc*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x1C;  // repository.item-desc-size (ItemDesc): a repository's item record

        // repository.item-desc-of-object (ItemDesc), at the running build's address: an item of that object: kind 1, no repository, place -1 -1
        ItemDesc* Construct(std::int32_t object) { return EngineTypes::FunctionAt<ItemDesc*(__thiscall*)(ItemDesc*, std::int32_t)>(EngineTypes::Address::ItemDesc_Construct)(this, object); }
    };
#pragma pack(pop)

    static_assert(offsetof(ItemDesc, prototypeId) == 0x0);
    static_assert(offsetof(ItemDesc, objectId) == 0x4);
    static_assert(offsetof(ItemDesc, count) == 0x8);
    static_assert(offsetof(ItemDesc, kind) == 0xC);
    static_assert(offsetof(ItemDesc, place) == 0x14);
}
