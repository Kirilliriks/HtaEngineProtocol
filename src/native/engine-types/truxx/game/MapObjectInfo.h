// truxx/game/MapObjectInfo.h
//
// The game's MapObjectInfo (its source file not named in hta.exe: placed by its family (?)).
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
    struct MapObjectInfo
    {
        const char* name;  // 0x0 map-info.object-info-name (MapObjectInfo): an engine string (its text first)
        std::byte unknown4[0x30];
        const char* levelName;  // 0x34 map-info.object-info-level (MapObjectInfo): its level's name, an engine string
        std::byte unknown38[0x8];
        std::byte priceMap;  // 0x40 map-info.prices (MapObjectInfo): std::map<int prototype id, {float buy, float sell}>, an hta::StdMap of PriceNodes from here

        MapObjectInfo() = delete;
        MapObjectInfo(const MapObjectInfo&) = delete;
        MapObjectInfo& operator=(const MapObjectInfo&) = delete;

        static MapObjectInfo* At(std::uintptr_t address) { return reinterpret_cast<MapObjectInfo*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // map-info.clear-prices (MapObjectInfo), at the running build's address, eax the first 1, the rest on the stack: its prices' map emptied
        static void ClearPrices(MapObjectInfo* info) { EngineTypes::FunctionAt<void(__stdcall*)(MapObjectInfo*)>(EngineTypes::Address::MapObjectInfo_ClearPrices)(info); }
        // map-info.insert-price (MapObjectInfo), at the running build's address, eax, ebx the first 2, the rest on the stack: std::map::insert of {int prototypeId, float buy, float sell}; a prototype already there keeps its own
        static void* InsertPrice(void* prices, const void* entry, void* result) { return EngineTypes::FunctionAt<void*(__stdcall*)(void*, const void*, void*)>(EngineTypes::Address::MapObjectInfo_InsertPrice)(prices, entry, result); }
        // map-info.price-tree-next (MapObjectInfo), at the running build's address, edx the first 1, the rest on the stack: the prices' map's next node in key order (the head after the last)
        static void NextPriceNode(std::uintptr_t* node) { EngineTypes::FunctionAt<void(__stdcall*)(std::uintptr_t*)>(EngineTypes::Address::MapObjectInfo_NextPriceNode)(node); }
    };
#pragma pack(pop)

    static_assert(offsetof(MapObjectInfo, name) == 0x0);
    static_assert(offsetof(MapObjectInfo, levelName) == 0x34);
    static_assert(offsetof(MapObjectInfo, priceMap) == 0x40);
}
