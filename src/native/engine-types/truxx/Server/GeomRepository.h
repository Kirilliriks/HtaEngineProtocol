// truxx/Server/GeomRepository.h
//
// The game's GeomRepository (hta.exe: truxx\Server\GeomRepository.cpp).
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
    struct Chest;
    struct IntSetNode;
    struct ItemDesc;

#pragma pack(push, 1)
    struct GeomRepository
    {
        std::byte unknown0[0x44];
        std::byte* itemsBegin;  // 0x44 repository.items-begin (GeomRepository): its first ItemDesc (ItemDesc::Size bytes each)
        std::byte* itemsEnd;  // 0x48 repository.items-end (GeomRepository): past its last ItemDesc
        std::byte unknown4C[0x8];
        IntSetNode* chests;  // 0x54 repository.chests (GeomRepository): head node of its chests' set (object ids)
        std::byte unknown58[0x8];
        std::int32_t sortStyle;  // 0x60 repository.sort-style (GeomRepository): saved as SortStyle

        GeomRepository() = delete;
        GeomRepository(const GeomRepository&) = delete;
        GeomRepository& operator=(const GeomRepository&) = delete;

        static GeomRepository* At(std::uintptr_t address) { return reinterpret_cast<GeomRepository*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x48, repository.place-item-function (GeomRepository): at that place of the grid; false: taken
        bool PlaceItem(const ItemDesc* item, const std::int32_t* place) { return EngineTypes::Virtual<bool(__thiscall*)(GeomRepository*, const ItemDesc*, const std::int32_t*)>(this, 0x48)(this, item, place); }
        // function table +0x40, repository.remove-empty-items-function (GeomRepository): the items left without an object or amount
        void RemoveEmptyItems() { EngineTypes::Virtual<void(__thiscall*)(GeomRepository*)>(this, 0x40)(this); }

        // repository.remove-object (GeomRepository), at the running build's address: the object's item leaves the repository; false when it has none
        bool RemoveObject(std::int32_t objectId) { return EngineTypes::FunctionAt<bool(__thiscall*)(GeomRepository*, std::int32_t)>(EngineTypes::Address::GeomRepository_RemoveObject)(this, objectId); }
        // repository.find-object-item (GeomRepository), at the running build's address: the index of the object's item; the item count when it has none
        std::int32_t FindObjectItem(std::int32_t objectId) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(GeomRepository*, std::int32_t)>(EngineTypes::Address::GeomRepository_FindObjectItem)(this, objectId); }
        // repository.take-amount (GeomRepository), at the running build's address: an object's item leaves the repository, the object stays
        bool TakeAmount(std::int32_t index, std::int32_t amount) { return EngineTypes::FunctionAt<bool(__thiscall*)(GeomRepository*, std::int32_t, std::int32_t)>(EngineTypes::Address::GeomRepository_TakeAmount)(this, index, amount); }
        // repository.add-item (GeomRepository), at the running build's address: at its first free place from the row; false: no room
        bool AddItem(const ItemDesc* item, std::int32_t startRow) { return EngineTypes::FunctionAt<bool(__thiscall*)(GeomRepository*, const ItemDesc*, std::int32_t)>(EngineTypes::Address::GeomRepository_AddItem)(this, item, startRow); }
        // repository.add-chest (GeomRepository), at the running build's address: a chest's items into a ground repository
        bool AddChest(Chest* chest) { return EngineTypes::FunctionAt<bool(__thiscall*)(GeomRepository*, Chest*)>(EngineTypes::Address::GeomRepository_AddChest)(this, chest); }
        // repository.remove-amount (GeomRepository), at the running build's address
        void RemoveAmount(std::int32_t index, std::int32_t amount) { EngineTypes::FunctionAt<void(__thiscall*)(GeomRepository*, std::int32_t, std::int32_t)>(EngineTypes::Address::GeomRepository_RemoveAmount)(this, index, amount); }
    };
#pragma pack(pop)

    static_assert(offsetof(GeomRepository, itemsBegin) == 0x44);
    static_assert(offsetof(GeomRepository, itemsEnd) == 0x48);
    static_assert(offsetof(GeomRepository, chests) == 0x54);
    static_assert(offsetof(GeomRepository, sortStyle) == 0x60);
}
