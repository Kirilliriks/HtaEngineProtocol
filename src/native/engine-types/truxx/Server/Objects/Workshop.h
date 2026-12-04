// truxx/Server/Objects/Workshop.h
//
// The game's Workshop (hta.exe: truxx\Server\Objects\Workshop.cpp), a Building.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Building.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct ArticleNode;
    struct GeomRepository;
    struct String;
    struct Vehicle;
    struct VehiclePart;

#pragma pack(push, 1)
    struct Workshop : Building
    {
        std::byte unknown78[0x68];
        ArticleNode* articlesHead;  // 0xE0 workshop.articles-head (Workshop): what the town trades, std::map<prototype id, Article>: its head node
        std::uint32_t articlesSize;  // 0xE4 workshop.articles-size (Workshop)
        std::byte unknownE8[0x4];
        std::byte originalObjects;  // 0xEC workshop.original-objects (Workshop): a std::vector<int> (StdVector: take its address): the object ids of its storages' own offer

        Workshop() = delete;
        Workshop(const Workshop&) = delete;
        Workshop& operator=(const Workshop&) = delete;

        static Workshop* At(std::uintptr_t address) { return reinterpret_cast<Workshop*>(address); }

        static constexpr std::int32_t FuelUnitPrice = 0x1;  // workshop.fuel-unit-price (Workshop): what one unit of fuel costs
        static constexpr std::int32_t SkinPrice = 0xA;  // workshop.skin-price (Workshop): what a skin costs

        // workshop.ware-sell-price (Workshop), at the running build's address: what the player gets for one of the ware (a prototype id)
        std::int32_t GetWareSellPrice(std::int32_t ware) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Workshop*, std::int32_t)>(EngineTypes::Address::Workshop_GetWareSellPrice)(this, ware); }
        // workshop.sell-wares (Workshop), at the running build's address: the shop's stock goes down and the player's statistic counts them (the wares themselves the caller makes)
        bool SellWares(std::int32_t ware, std::int32_t count) { return EngineTypes::FunctionAt<bool(__thiscall*)(Workshop*, std::int32_t, std::int32_t)>(EngineTypes::Address::Workshop_SellWares)(this, ware, count); }
        // workshop.get-storage (Workshop), at the running build's address: null: none of that kind
        GeomRepository* GetStorage(std::int32_t kind) { return EngineTypes::FunctionAt<GeomRepository*(__thiscall*)(Workshop*, std::int32_t)>(EngineTypes::Address::Workshop_GetStorage)(this, kind); }
        // workshop.town-repair-coefficient (Workshop), at the running build's address: the town's coefficient of the part's repair
        float GetTownRepairCoefficient(VehiclePart* part) { return EngineTypes::FunctionAt<float(__thiscall*)(Workshop*, VehiclePart*)>(EngineTypes::Address::Workshop_GetTownRepairCoefficient)(this, part); }
        // workshop.part-repair-price (Workshop), at the running build's address: what the part's full repair costs
        std::int32_t GetPartRepairPrice(Obj* part) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Workshop*, Obj*)>(EngineTypes::Address::Workshop_GetPartRepairPrice)(this, part); }
        // workshop.chassis-repair-unit-price (Workshop), at the running build's address: one unit of the player's truck's hull repair; -1 without a truck
        float GetChassisRepairUnitPrice() { return EngineTypes::FunctionAt<float(__thiscall*)(Workshop*)>(EngineTypes::Address::Workshop_GetChassisRepairUnitPrice)(this); }
        // workshop.round-price (Workshop), at the running build's address, __stdcall: a service's price as the game rounds it: below 0.0001 nothing, below 1 one, else the nearest whole
        static std::int32_t RoundPrice(float price) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(float)>(EngineTypes::Address::Workshop_RoundPrice)(price); }
        // workshop.town-item-buy-price (Workshop), at the running build's address, eax, ecx the first 2, the rest on the stack: what the town asks for the object
        static std::int32_t TownItemBuyPrice(std::int32_t townId, std::int32_t objectId) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(std::int32_t, std::int32_t)>(EngineTypes::Address::Workshop_TownItemBuyPrice)(townId, objectId); }
        // workshop.town-item-sell-price (Workshop), at the running build's address, eax, ecx the first 2, the rest on the stack: what the town pays for it
        static std::int32_t TownItemSellPrice(std::int32_t townId, std::int32_t objectId) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(std::int32_t, std::int32_t)>(EngineTypes::Address::Workshop_TownItemSellPrice)(townId, objectId); }
        // workshop.make-vehicle-to-sell (Workshop), at the running build's address, eax the first 1, the rest on the stack: a try-on truck of the prototype (the interface's VehicleToSell)
        static Vehicle* MakeVehicleToSell(std::int32_t prototype) { return EngineTypes::FunctionAt<Vehicle*(__stdcall*)(std::int32_t)>(EngineTypes::Address::Workshop_MakeVehicleToSell)(prototype); }
        // workshop.clear-vehicle-to-sell (Workshop), at the running build's address, __stdcall: the try-on truck's parts taken off
        static void ClearVehicleToSell(Vehicle* vehicle) { EngineTypes::FunctionAt<void(__stdcall*)(Vehicle*)>(EngineTypes::Address::Workshop_ClearVehicleToSell)(vehicle); }
        // workshop.delete-vehicle-to-sell (Workshop), at the running build's address, ecx the first 1, the rest on the stack: __fastcall: the try-on truck deleted
        static bool DeleteVehicleToSell(std::int32_t vehicleId) { return EngineTypes::FunctionAt<bool(__stdcall*)(std::int32_t)>(EngineTypes::Address::Workshop_DeleteVehicleToSell)(vehicleId); }
        // workshop.exchange-part (Workshop), at the running build's address, __stdcall: the trade window's deal of a cabin or basket (slotName an engine string)
        static bool ExchangePart(void* window, const void* slotName) { return EngineTypes::FunctionAt<bool(__stdcall*)(void*, const void*)>(EngineTypes::Address::Workshop_ExchangePart)(window, slotName); }
        // workshop.sell-trunk-items (Workshop), at the running build's address, __stdcall: the trade window's sold trunk items to the town
        static void SellTrunkItems(void* window) { EngineTypes::FunctionAt<void(__stdcall*)(void*)>(EngineTypes::Address::Workshop_SellTrunkItems)(window); }
        // workshop.sell-to-town (Workshop), at the running build's address, __stdcall: the object to the town at its price (window null: the item sale's)
        static bool SellToTown(void* window, std::int32_t objectId) { return EngineTypes::FunctionAt<bool(__stdcall*)(void*, std::int32_t)>(EngineTypes::Address::Workshop_SellToTown)(window, objectId); }
        // inventory-ui.restore-sold-item (Workshop), at the running build's address, eax the first 1, the rest on the stack: a sold item back as the shop keeps what it buys
        static void RestoreSoldItem(Obj* item) { EngineTypes::FunctionAt<void(__stdcall*)(Obj*)>(EngineTypes::Address::Workshop_RestoreSoldItem)(item); }
        // workshop.trade-window-kind-of (Workshop), at the running build's address, ecx the first 1, the rest on the stack: 0 truck, 1 cabin, 2 basket
        static std::int32_t TradeWindowKindOf(std::int32_t objectId) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(std::int32_t)>(EngineTypes::Address::Workshop_TradeWindowKindOf)(objectId); }
        // workshop.trade-window-fill (Workshop), at the running build's address, eax the first 1, the rest on the stack: its lists as its opening and refresh make them (bool in al)
        static std::uint32_t TradeWindowFill(void* window, std::int32_t flag) { return EngineTypes::FunctionAt<std::uint32_t(__stdcall*)(void*, std::int32_t)>(EngineTypes::Address::Workshop_TradeWindowFill)(window, flag); }
        // workshop.trade-window-sum (Workshop), at the running build's address, eax the first 1, the rest on the stack: the price of a side's chosen items
        static std::int32_t TradeWindowSum(void* window, std::int32_t side) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(void*, std::int32_t)>(EngineTypes::Address::Workshop_TradeWindowSum)(window, side); }
        // workshop.trade-window-clear-items (Workshop), at the running build's address, eax the first 1, the rest on the stack: a std::map<int, ItemDesc*> of the window emptied
        static void TradeWindowClearItems(void* items) { EngineTypes::FunctionAt<void(__stdcall*)(void*)>(EngineTypes::Address::Workshop_TradeWindowClearItems)(items); }
        // workshop.health-unit-price-variable, the global at the running build's address: globalproperties.xml Repair HealthUnitPrice
        static float& HealthUnitPrice() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::Workshop_HealthUnitPrice); }
        // workshop.cabin-slot-name, the global at the running build's address: "CABIN": the slot argument of ExchangePart
        static String& CabinSlotName() { return EngineTypes::GlobalAt<String>(EngineTypes::Address::Workshop_CabinSlotName); }
        // workshop.basket-slot-name, the global at the running build's address: "BASKET"
        static String& BasketSlotName() { return EngineTypes::GlobalAt<String>(EngineTypes::Address::Workshop_BasketSlotName); }
    };
#pragma pack(pop)

    static_assert(offsetof(Workshop, articlesHead) == 0xE0);
    static_assert(offsetof(Workshop, articlesSize) == 0xE4);
    static_assert(offsetof(Workshop, originalObjects) == 0xEC);
}
