// WorkshopService.h
//
// A town workshop's services to the player's truck: the town window's service page repairs it
// (the truck's health, then each part's own), refuels it and recharges its guns, each for money,
// from its "all" buttons (the whole truck) and its lists' items (one part or gun). Those six
// functions are patched to raise WorkshopServiceEvent before and after (the truck and the money
// changed in between); so is the skin window's buying (a fixed price; looking at skins is free),
// and the exchange window's deal (WorkshopTradeEvent: a cabin, a basket or the whole truck). The
// exchange window's opening, its lists read again and its reset raise TradeWindowEvent. The
// prices are the workshop's own, for any vehicle (another player's truck too), and so is the way
// a repair writes a part's health.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <map>
#include <string>

namespace Engine
{
    class WorkshopService
    {
    public:
        WorkshopService() = delete;

        static bool Install(std::string& errorMessage);
        // WorkshopTradeEvent: the exchange window's "deal"
        static bool InstallTrade(std::string& errorMessage);
        // TradeWindowEvent: the exchange window opened, changed and closing
        static bool InstallTradeWindow(std::string& errorMessage);

        // What the town's workshop asks for amount of a service to the vehicle (Repair: of the part
        // in slotName, null or "CHASSIS" the vehicle's health; Recharge: shells of gun); -1 when
        // there is no workshop, no such part or no gun.
        static std::int32_t GetPrice(std::uintptr_t town, std::uintptr_t vehicle, EngineProtocolWorkshopService service,
                                     const char* slotName, std::uintptr_t gun, float amount);

        // A part's own health ("CHASSIS": the vehicle's) and its maximum; false without the part.
        static bool GetPartHealth(std::uintptr_t vehicle, const char* slotName, float& health, float& maximum);
        // Writes it through its property (kept in 0 .. maximum), as a repair does.
        static bool SetPartHealth(std::uintptr_t vehicle, const char* slotName, float health);
        // The vehicle's fuel written through its chassis' fuel property (kept in 0 .. its maximum),
        // as a refuel does; false without a chassis.
        static bool SetFuel(std::uintptr_t vehicle, float fuel);
        // A skin (0 .. skin-count - 1) on the vehicle as the skin window puts it, made the paid
        // one of that window when it is hidden next (unless the player buys one there first).
        static bool SetSkin(std::uintptr_t vehicle, std::int32_t skin);
        // The vehicle's part in that slot ("CHASSIS": its chassis); 0 without one.
        static std::uintptr_t GetPart(std::uintptr_t vehicle, const char* slotName);

        // The town's workshop serves the player's truck as its own service page does, with the
        // player's money: targetObjectId -1, the page's "all" button of the service (Repair all:
        // the hull first, then each part; Refuel all; Recharge all: each gun in order; each cut to
        // the money); else that list's item of the object (Repair: the truck itself - its hull - or
        // a part; Refuel: the truck; Recharge: a gun) at units, nothing when their price is more
        // than the money. Meanwhile the UI's current town is this town (the refuel item prices by
        // it). The game's own handlers run (no WorkshopServiceEvent); for another truck the caller
        // makes it the player's first (PlayerVehicle's stand-in) with its owner's money, and what
        // the game took is the money gone. False: not Repair, Refuel or Recharge, no workshop, no
        // player's truck, or the data is missing.
        static bool Serve(std::uintptr_t town, EngineProtocolWorkshopService service, std::int32_t targetObjectId,
                          std::int32_t units);

    private:
        // void __stdcall (ServicePage*), ret 0x4
        static void __stdcall RefuelAllHook(std::uintptr_t page);
        static void __stdcall RepairAllHook(std::uintptr_t page);
        static void __stdcall RechargeAllHook(std::uintptr_t page);
        // void __thiscall (ListWnd*)(ItemWnd* item), ret 0x4
        static void __fastcall RepairItemHook(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item);
        static void __fastcall RefuelItemHook(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item);
        static void __fastcall RechargeItemHook(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item);

        // void (SkinsWnd* in eax): the skin window's buying
        static void __stdcall BuySkinHook(std::uintptr_t window);
        // int __thiscall SkinsWnd::Hide()
        static std::uintptr_t __fastcall SkinWindowHideHook(std::uintptr_t window, std::uintptr_t unused);
        // int __thiscall (ZnayuKakProdatWnd*)(int, int command, int, int), ret 0x10
        static std::int32_t __fastcall TradeWindowCommandHook(std::uintptr_t window, std::uintptr_t unused,
                                                              std::int32_t sender, std::int32_t command,
                                                              std::int32_t value, std::int32_t extra);
        static void RaiseTrade(EngineProtocolWorkshopServiceStage stage, std::int32_t kind, std::int32_t price);
        // int (window in eax, player's truck in edi)(int workshopId, int workshopVehicleId), ret 0x8
        static std::int32_t __stdcall TradeWindowOpenHook(std::uintptr_t window, std::uintptr_t tradedObject,
                                                          std::int32_t workshopId, std::int32_t workshopVehicleId);
        // void (window in eax)
        static void __stdcall TradeWindowRefreshHook(std::uintptr_t window);
        // void __thiscall (ZnayuKakProdatWnd*)(int dealt), ret 0x4
        static void __fastcall TradeWindowResetHook(std::uintptr_t window, std::uintptr_t unused, std::int32_t dealt);
        static void RaiseTradeWindow(std::uintptr_t window, EngineProtocolTradeWindowStage stage, std::int32_t dealt);

        static void Raise(EngineProtocolWorkshopService service, EngineProtocolWorkshopServiceStage stage,
                          std::int32_t targetObjectId, std::int32_t skin = -1);
        static std::int32_t PaidSkin(std::uintptr_t window);
        static std::int32_t ItemTarget(std::uintptr_t item);
        // Serve's list item: the game's item's function table with this GetUnits, which gives the
        // units Serve keeps at ItemUnitsOffset instead of the item's amount control
        static std::int32_t __fastcall StandInItemUnits(std::uintptr_t item, std::uintptr_t unused);
        static const std::uintptr_t* StandInItemFunctions(std::uintptr_t itemFunctionTable);

        // The part in that slot of the vehicle's parts tree; 0 when there is none.
        static std::uintptr_t FindPart(std::uintptr_t vehicle, const char* slotName);
        static bool IsChassisSlot(const char* slotName);
        static std::int32_t GetRepairPrice(std::uintptr_t workshop, std::uintptr_t vehicle, const char* slotName,
                                           float amount);
        static std::int32_t GetRechargePrice(std::uintptr_t gun, float amount);
        static std::int32_t GetUnitsPrice(float unitPrice, float amount);

        using PageFunction = void(__stdcall*)(std::uintptr_t page);
        using ItemFunction = void(__fastcall*)(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item);
        static inline PageFunction originalRefuelAll = nullptr;
        static inline PageFunction originalRepairAll = nullptr;
        static inline PageFunction originalRechargeAll = nullptr;
        static inline ItemFunction originalRepairItem = nullptr;
        static inline ItemFunction originalRefuelItem = nullptr;
        static inline ItemFunction originalRechargeItem = nullptr;
        using BuySkinFunction = void(__stdcall*)(std::uintptr_t window);
        using HideFunction = std::uintptr_t(__fastcall*)(std::uintptr_t window, std::uintptr_t unused);
        static inline BuySkinFunction originalBuySkin = nullptr;
        static inline HideFunction originalSkinWindowHide = nullptr;
        using CommandFunction = std::int32_t(__fastcall*)(std::uintptr_t window, std::uintptr_t unused,
                                                          std::int32_t sender, std::int32_t command, std::int32_t value,
                                                          std::int32_t extra);
        static inline CommandFunction originalTradeWindowCommand = nullptr;
        using TradeWindowOpenFunction = std::int32_t(__stdcall*)(std::uintptr_t window, std::uintptr_t tradedObject,
                                                                 std::int32_t workshopId, std::int32_t workshopVehicleId);
        using TradeWindowRefreshFunction = void(__stdcall*)(std::uintptr_t window);
        using TradeWindowResetFunction = void(__fastcall*)(std::uintptr_t window, std::uintptr_t unused, std::int32_t dealt);
        static inline TradeWindowOpenFunction originalTradeWindowOpen = nullptr;
        static inline TradeWindowRefreshFunction originalTradeWindowRefresh = nullptr;
        static inline TradeWindowResetFunction originalTradeWindowReset = nullptr;
        static inline std::uintptr_t openingTradeWindow = 0;  // the window its opening reads (Opened, not Changed)
        // vehicle object id -> the skin its skin window is to take as the paid one (SetSkin)
        static inline std::map<std::int32_t, std::int32_t> givenBackSkins;
    };
}
