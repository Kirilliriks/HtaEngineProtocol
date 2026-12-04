// WorkshopService.cpp

#include "engine/WorkshopService.h"

#include "protocol/Protocol.h"
#include "engine/UserInterface.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/game/uiWindows/AdvancedButton.h"
#include "truxx/game/uiWindows/CharWindows/GarageWnd.h"
#include "truxx/game/uiWindows/CharWindows/SkinsWnd.h"
#include "truxx/game/uiWindows/CharWindows/ZnayuKakProdatWnd.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/Base/FloatProperty.h"
#include "truxx/Server/Objects/Workshop.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"
#include "truxx/Server/Objects/Guns/Gun.h"
#include "truxx/Server/Objects/Player.h"
#include "truxx/game/CMiracle3d.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Chassis.h"
#include "truxx/Server/Objects/Guns/CompoundGun.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PlayerVehicle.h"
#include "engine/WorkshopHooks.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "memory/ScopedValue.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "truxx/Server/Objects/Guns/CompoundGunNode.h"
#include "truxx/Server/Objects/VehiclePartNode.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string_view>
#include <vector>

namespace
{
    constexpr const char* ChassisSlotName = "CHASSIS";
    constexpr std::size_t MaximumSlotNameLength = 63;

    inline EngineClassName VehiclePart{"VehiclePart"};

    std::uintptr_t GetPlayerTruck()
    {
        const hta::Player* const player = hta::Player::Instance();
        if (player == nullptr)
        {
            return 0;
        }
        const std::int32_t vehicleId = player->vehicleId;
        return vehicleId >= 0 ? Engine::ObjContainerHooks::FindObject(vehicleId) : 0;
    }

    std::uintptr_t GetChassis(std::uintptr_t vehicle)
    {
        std::uintptr_t chassis = 0;
        hta::ForEachObject(hta::Vehicle::At(vehicle)->parts, hta::MaximumParts, [&](std::uintptr_t part) {
            if (chassis == 0 && EngineObject::At(part)->IsKindOf(EngineClasses::Chassis))
            {
                chassis = part;
            }
        });
        return chassis;
    }
}

namespace Engine
{
    bool WorkshopService::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.workshopRefuelAll, &RefuelAllHook, originalRefuelAll, errorMessage) &&
               CodePatcher::Install(hooks.workshopRepairAll, &RepairAllHook, originalRepairAll, errorMessage) &&
               CodePatcher::Install(hooks.workshopRechargeAll, &RechargeAllHook, originalRechargeAll, errorMessage) &&
               CodePatcher::Install(hooks.workshopRepairItem, &RepairItemHook, originalRepairItem, errorMessage) &&
               CodePatcher::Install(hooks.workshopRefuelItem, &RefuelItemHook, originalRefuelItem, errorMessage) &&
               CodePatcher::Install(hooks.workshopRechargeItem, &RechargeItemHook, originalRechargeItem, errorMessage) &&
               CodePatcher::Install(hooks.workshopBuySkin, {{CodePatcher::Register::Eax}, 0},
                                    reinterpret_cast<const void*>(&BuySkinHook),
                                    *reinterpret_cast<std::uintptr_t*>(&originalBuySkin), errorMessage) &&
               CodePatcher::Install(hooks.workshopSkinWindowHide, &SkinWindowHideHook, originalSkinWindowHide,
                                    errorMessage);
    }

    bool WorkshopService::InstallTrade(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.workshopTradeWindowCommand, &TradeWindowCommandHook,
                                    originalTradeWindowCommand, errorMessage);
    }

    bool WorkshopService::InstallTradeWindow(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.workshopTradeWindowOpen,
                                    {{CodePatcher::Register::Eax, CodePatcher::Register::Edi}, 2},
                                    reinterpret_cast<const void*>(&TradeWindowOpenHook),
                                    *reinterpret_cast<std::uintptr_t*>(&originalTradeWindowOpen), errorMessage) &&
               CodePatcher::Install(hooks.workshopTradeWindowRefresh, {{CodePatcher::Register::Eax}, 0},
                                    reinterpret_cast<const void*>(&TradeWindowRefreshHook),
                                    *reinterpret_cast<std::uintptr_t*>(&originalTradeWindowRefresh), errorMessage) &&
               CodePatcher::Install(hooks.workshopTradeWindowReset, &TradeWindowResetHook, originalTradeWindowReset,
                                    errorMessage);
    }

    void WorkshopService::RaiseTradeWindow(std::uintptr_t window, EngineProtocolTradeWindowStage stage,
                                           std::int32_t dealt)
    {
        const hta::ZnayuKakProdatWnd& trade = *hta::ZnayuKakProdatWnd::At(window);
        if (trade.tradedObject < 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_TradeWindow))
        {
            return;  // not open
        }
        // the window keeps no player's truck: its deal works on the one the game takes as the player's
        const std::uintptr_t vehicle = GetPlayerTruck();
        const std::int32_t vehicleId = vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1;
        if (vehicleId < 0)
        {
            Log::Write("trade window: open without a player's truck; not raised");
            return;
        }
        EngineProtocolTradeWindowEvent event{};
        event.stage = stage;
        event.kind = trade.kind;
        event.window = reinterpret_cast<void*>(window);
        event.workshopObjectId = trade.workshop;
        event.vehicleObjectId = vehicleId;
        event.tradeVehicleObjectId = trade.workshopVehicle;
        event.playerPrice = trade.playerPrice;
        event.workshopPrice = trade.workshopPrice;
        event.dealt = dealt;
        EventDispatcher::Dispatch(EngineProtocolEvent_TradeWindow, &event);
    }

    // The opening clears the window, fills it and reads it with the refresh (0x0048DC8B); it returns
    // 0 when the trucks do not fit the window (nothing raised then).
    std::int32_t __stdcall WorkshopService::TradeWindowOpenHook(std::uintptr_t window, std::uintptr_t tradedObject,
                                                                std::int32_t workshopId, std::int32_t workshopVehicleId)
    {
        openingTradeWindow = window;
        const std::int32_t opened = originalTradeWindowOpen(window, tradedObject, workshopId, workshopVehicleId);
        openingTradeWindow = 0;
        if (opened != 0)
        {
            RaiseTradeWindow(window, EngineProtocolTradeWindowStage_Opened, 0);
        }
        return opened;
    }

    void __stdcall WorkshopService::TradeWindowRefreshHook(std::uintptr_t window)
    {
        originalTradeWindowRefresh(window);
        if (window != openingTradeWindow)
        {
            RaiseTradeWindow(window, EngineProtocolTradeWindowStage_Changed, 0);
        }
    }

    // Closing is raised while the window still holds the trucks and prices (the original clears them).
    void __fastcall WorkshopService::TradeWindowResetHook(std::uintptr_t window, std::uintptr_t unused,
                                                          std::int32_t dealt)
    {
        RaiseTradeWindow(window, EngineProtocolTradeWindowStage_Closing, dealt != 0 ? 1 : 0);
        originalTradeWindowReset(window, unused, dealt);
    }

    void WorkshopService::RaiseTrade(EngineProtocolWorkshopServiceStage stage, std::int32_t kind, std::int32_t price)
    {
        const std::uintptr_t vehicle = GetPlayerTruck();
        EngineProtocolWorkshopTradeEvent event{stage, kind, vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1,
                                               reinterpret_cast<void*>(vehicle), price};
        EventDispatcher::Dispatch(EngineProtocolEvent_WorkshopTrade, &event);
    }

    // the deal is command trade-deal-command with 1 (0x0048DAA7). A made deal resets the window before the
    // command returns ([hooks] workshop-trade-window-reset -> vtable+0x108 0x0048D7F0: kind 3, prices -1), so the "after" event takes
    // the kind and the price read before the deal; only the truck is read again (a bought truck is new).
    std::int32_t __fastcall WorkshopService::TradeWindowCommandHook(std::uintptr_t window, std::uintptr_t unused,
                                                                    std::int32_t sender, std::int32_t command,
                                                                    std::int32_t value, std::int32_t extra)
    {
        const Protocol::Workshop& data = Protocol::Get().workshop;
        const bool deal = command == static_cast<std::int32_t>(data.tradeDealCommand) && value == 1 &&
                          EventDispatcher::HasListeners(EngineProtocolEvent_WorkshopTrade);
        std::int32_t kind = -1;
        std::int32_t price = -1;
        if (deal)
        {
            const hta::ZnayuKakProdatWnd& trade = *hta::ZnayuKakProdatWnd::At(window);
            kind = trade.kind;
            price = trade.playerPrice >= 0 && trade.workshopPrice >= 0 ? trade.workshopPrice - trade.playerPrice : -1;
            RaiseTrade(EngineProtocolWorkshopServiceStage_Before, kind, price);
        }
        const std::int32_t result = originalTradeWindowCommand(window, unused, sender, command, value, extra);
        if (deal)
        {
            RaiseTrade(EngineProtocolWorkshopServiceStage_After, kind, price);
        }
        return result;
    }

    std::uintptr_t WorkshopService::GetPart(std::uintptr_t vehicle, const char* slotName)
    {
        if (!ObjContainerHooks::IsVehicle(vehicle))
        {
            return 0;
        }
        return IsChassisSlot(slotName) ? GetChassis(vehicle) : FindPart(vehicle, slotName);
    }

    void WorkshopService::Raise(EngineProtocolWorkshopService service, EngineProtocolWorkshopServiceStage stage,
                                std::int32_t targetObjectId, std::int32_t skin)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_WorkshopService))
        {
            return;
        }
        const std::uintptr_t vehicle = GetPlayerTruck();
        EngineProtocolWorkshopServiceEvent event{service, stage, vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1,
                                                 reinterpret_cast<void*>(vehicle), targetObjectId, skin};
        EventDispatcher::Dispatch(EngineProtocolEvent_WorkshopService, &event);
    }

    std::int32_t WorkshopService::ItemTarget(std::uintptr_t item)
    {
        return item != 0 ? hta::AdvancedButton::At(item)->objectId : -1;
    }

    void __stdcall WorkshopService::RefuelAllHook(std::uintptr_t page)
    {
        Raise(EngineProtocolWorkshopService_Refuel, EngineProtocolWorkshopServiceStage_Before, -1);
        originalRefuelAll(page);
        Raise(EngineProtocolWorkshopService_Refuel, EngineProtocolWorkshopServiceStage_After, -1);
    }

    namespace
    {
        constexpr std::size_t ServiceWindowSize = 0x400;  // a stand-in page or item: past every field read
        constexpr std::size_t ItemUnitsOffset = 0x3F0;    // where Serve's item keeps its units
        // the fields Serve writes lie inside the stand-in, the item's before its units
        static_assert(sizeof(hta::GarageWnd) <= ServiceWindowSize);
        static_assert(sizeof(hta::AdvancedButton) <= ItemUnitsOffset);
        static_assert(ItemUnitsOffset + sizeof(std::int32_t) <= ServiceWindowSize);
    }

    std::int32_t __fastcall WorkshopService::StandInItemUnits(std::uintptr_t item, std::uintptr_t)
    {
        return EngineMemory::Read<std::int32_t>(item + ItemUnitsOffset);
    }

    const std::uintptr_t* WorkshopService::StandInItemFunctions(std::uintptr_t itemFunctionTable)
    {
        static std::map<std::uintptr_t, std::vector<std::uintptr_t>> copies;  // by the game's table
        const Protocol::Workshop& layout = Protocol::Get().workshop;
        std::vector<std::uintptr_t>& functions = copies[itemFunctionTable];
        if (functions.empty())
        {
            functions.resize(layout.repairItemFunctions);
            for (std::size_t index = 0; index < functions.size(); ++index)
            {
                functions[index] = EngineMemory::Read<std::uintptr_t>(itemFunctionTable + index * 4);
            }
            functions[layout.serviceItemUnitsFunction / 4] = reinterpret_cast<std::uintptr_t>(&StandInItemUnits);
        }
        return functions.data();
    }

    bool WorkshopService::Serve(std::uintptr_t town, EngineProtocolWorkshopService service, std::int32_t targetObjectId,
                                std::int32_t units)
    {
        const Protocol& data = Protocol::Get();
        const Protocol::Workshop& layout = data.workshop;
        // the page's "all" button and the list's item of the service, the unpatched ones (no events)
        PageFunction all = nullptr;
        ItemFunction item = nullptr;
        std::uintptr_t itemFunctionTable = 0;
        switch (service)
        {
        case EngineProtocolWorkshopService_Repair:
            all = originalRepairAll != nullptr ? originalRepairAll
                                               : reinterpret_cast<PageFunction>(data.hooks.workshopRepairAll.address);
            item = originalRepairItem != nullptr ? originalRepairItem
                                                 : reinterpret_cast<ItemFunction>(data.hooks.workshopRepairItem.address);
            itemFunctionTable = layout.repairItemFunctionTable;
            break;
        case EngineProtocolWorkshopService_Refuel:
            all = originalRefuelAll != nullptr ? originalRefuelAll
                                               : reinterpret_cast<PageFunction>(data.hooks.workshopRefuelAll.address);
            item = originalRefuelItem != nullptr ? originalRefuelItem
                                                 : reinterpret_cast<ItemFunction>(data.hooks.workshopRefuelItem.address);
            itemFunctionTable = layout.refuelItemFunctionTable;
            break;
        case EngineProtocolWorkshopService_Recharge:
            all = originalRechargeAll != nullptr ? originalRechargeAll
                                                 : reinterpret_cast<PageFunction>(data.hooks.workshopRechargeAll.address);
            item = originalRechargeItem != nullptr
                       ? originalRechargeItem
                       : reinterpret_cast<ItemFunction>(data.hooks.workshopRechargeItem.address);
            itemFunctionTable = layout.rechargeItemFunctionTable;
            break;
        default:
            return false;
        }
        const std::uintptr_t workshop = WorkshopHooks::FindWorkshop(town);
        const std::uintptr_t manager = UserInterface::GetManager();
        if (workshop == 0 || manager == 0 || GetPlayerTruck() == 0 || all == nullptr || item == nullptr ||
            itemFunctionTable == 0 || layout.serviceItemUnitsFunction / 4 >= layout.repairItemFunctions)
        {
            return false;
        }
        const std::int32_t workshopId = EngineObject::At(workshop)->GetId();
        // the town windows' town, as while the player's town window is open
        const ScopedValue currentTown(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(manager)->currentTown), EngineObject::At(town)->GetId());
        alignas(16) std::array<std::uint8_t, ServiceWindowSize> window{};
        const auto windowAddress = reinterpret_cast<std::uintptr_t>(window.data());
        if (targetObjectId < 0)
        {
            hta::GarageWnd::At(windowAddress)->workshopId = workshopId;
            all(windowAddress);
            return true;
        }
        // the item's function table: the game's, its GetUnits answering the units below (StandInItemUnits)
        EngineMemory::Write<std::uintptr_t>(windowAddress,
                                            reinterpret_cast<std::uintptr_t>(StandInItemFunctions(itemFunctionTable)));
        hta::AdvancedButton& standIn = *hta::AdvancedButton::At(windowAddress);
        standIn.objectId = targetObjectId;
        standIn.workshopId = workshopId;
        EngineMemory::Write<std::int32_t>(windowAddress + ItemUnitsOffset, std::max(units, 0));
        item(0, 0, windowAddress);
        return true;
    }

    void __stdcall WorkshopService::RepairAllHook(std::uintptr_t page)
    {
        Raise(EngineProtocolWorkshopService_Repair, EngineProtocolWorkshopServiceStage_Before, -1);
        originalRepairAll(page);
        Raise(EngineProtocolWorkshopService_Repair, EngineProtocolWorkshopServiceStage_After, -1);
    }

    void __stdcall WorkshopService::RechargeAllHook(std::uintptr_t page)
    {
        Raise(EngineProtocolWorkshopService_Recharge, EngineProtocolWorkshopServiceStage_Before, -1);
        originalRechargeAll(page);
        Raise(EngineProtocolWorkshopService_Recharge, EngineProtocolWorkshopServiceStage_After, -1);
    }

    void __fastcall WorkshopService::RepairItemHook(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item)
    {
        const std::int32_t target = ItemTarget(item);
        Raise(EngineProtocolWorkshopService_Repair, EngineProtocolWorkshopServiceStage_Before, target);
        originalRepairItem(list, unused, item);
        Raise(EngineProtocolWorkshopService_Repair, EngineProtocolWorkshopServiceStage_After, target);
    }

    void __fastcall WorkshopService::RefuelItemHook(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item)
    {
        const std::int32_t target = ItemTarget(item);
        Raise(EngineProtocolWorkshopService_Refuel, EngineProtocolWorkshopServiceStage_Before, target);
        originalRefuelItem(list, unused, item);
        Raise(EngineProtocolWorkshopService_Refuel, EngineProtocolWorkshopServiceStage_After, target);
    }

    void __fastcall WorkshopService::RechargeItemHook(std::uintptr_t list, std::uintptr_t unused, std::uintptr_t item)
    {
        const std::int32_t target = ItemTarget(item);
        Raise(EngineProtocolWorkshopService_Recharge, EngineProtocolWorkshopServiceStage_Before, target);
        originalRechargeItem(list, unused, item);
        Raise(EngineProtocolWorkshopService_Recharge, EngineProtocolWorkshopServiceStage_After, target);
    }

    std::int32_t WorkshopService::PaidSkin(std::uintptr_t window)
    {
        return hta::SkinsWnd::At(window)->paidSkin;
    }

    void __stdcall WorkshopService::BuySkinHook(std::uintptr_t window)
    {
        givenBackSkins.erase(hta::SkinsWnd::At(window)->vehicleId);
        Raise(EngineProtocolWorkshopService_Skin, EngineProtocolWorkshopServiceStage_Before, -1, PaidSkin(window));
        originalBuySkin(window);
        Raise(EngineProtocolWorkshopService_Skin, EngineProtocolWorkshopServiceStage_After, -1, PaidSkin(window));
    }

    // a skin taken back (SetSkin) is the paid one again, so hiding puts it on the truck
    std::uintptr_t __fastcall WorkshopService::SkinWindowHideHook(std::uintptr_t window, std::uintptr_t unused)
    {
        hta::SkinsWnd& skins = *hta::SkinsWnd::At(window);
        const auto given = givenBackSkins.find(skins.vehicleId);
        if (given != givenBackSkins.end())
        {
            skins.paidSkin = given->second;
            givenBackSkins.erase(given);
        }
        return originalSkinWindowHide(window, unused);
    }

    bool WorkshopService::SetSkin(std::uintptr_t vehicle, std::int32_t skin)
    {
        // the skins a truck may wear: 8, the Community Remaster 16 (a number of each build)
        const auto skinCount = static_cast<std::int32_t>(Protocol::Get().workshop.skinCount);
        if (!ObjContainerHooks::IsVehicle(vehicle) || skin < 0 || skin >= skinCount)
        {
            return false;
        }
        hta::Vehicle& truck = *hta::Vehicle::At(vehicle);
        truck.SetSkin(truck.MapSkin(skin));
        givenBackSkins[EngineObject::At(vehicle)->GetId()] = skin;
        return true;
    }

    bool WorkshopService::IsChassisSlot(const char* slotName)
    {
        return slotName == nullptr || slotName[0] == '\0' || std::strcmp(slotName, ChassisSlotName) == 0;
    }

    // the vehicle's own parts (a std::map by slot name)
    std::uintptr_t WorkshopService::FindPart(std::uintptr_t vehicle, const char* slotName)
    {
        if (slotName == nullptr)
        {
            return 0;
        }
        const hta::VehiclePartNode* const node = hta::FindNodeIf(
            hta::Vehicle::At(vehicle)->parts, hta::MaximumParts, [slotName](const hta::VehiclePartNode& part) {
                return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(part.slotName), MaximumSlotNameLength) ==
                       slotName;
            });
        return node != nullptr ? reinterpret_cast<std::uintptr_t>(node->object) : 0;
    }

    bool WorkshopService::GetPartHealth(std::uintptr_t vehicle, const char* slotName, float& health, float& maximum)
    {
        if (!ObjContainerHooks::IsVehicle(vehicle))
        {
            return false;
        }
        if (IsChassisSlot(slotName))
        {
            const std::uintptr_t chassis = GetChassis(vehicle);
            if (chassis == 0)
            {
                return false;
            }
            health = hta::Chassis::At(chassis)->health;
            maximum = hta::Chassis::At(chassis)->maxHealth;
            return true;
        }
        const std::uintptr_t part = FindPart(vehicle, slotName);
        if (part == 0 || !EngineObject::At(part)->IsKindOf(VehiclePart))
        {
            return false;
        }
        health = hta::VehiclePart::At(part)->partHealth;
        maximum = hta::VehiclePart::At(part)->partMaxHealth;
        return true;
    }

    bool WorkshopService::SetPartHealth(std::uintptr_t vehicle, const char* slotName, float health)
    {
        float current = 0.0f;
        float maximum = 0.0f;
        if (!GetPartHealth(vehicle, slotName, current, maximum))
        {
            return false;
        }
        const float value = std::clamp(health, 0.0f, std::max(maximum, 0.0f));
        std::byte* const property = IsChassisSlot(slotName) ? &hta::Chassis::At(GetChassis(vehicle))->vehicleHealthProperty
                                                            : &hta::VehiclePart::At(FindPart(vehicle, slotName))->healthProperty;
        hta::FloatProperty::At(reinterpret_cast<std::uintptr_t>(property))->Set(value);
        return true;
    }

    bool WorkshopService::SetFuel(std::uintptr_t vehicle, float fuel)
    {
        const std::uintptr_t chassis = ObjContainerHooks::IsVehicle(vehicle) ? GetChassis(vehicle) : 0;
        if (chassis == 0)
        {
            return false;
        }
        const float maximum = hta::Chassis::At(chassis)->maxFuel;
        const float value = std::clamp(fuel, 0.0f, std::max(maximum, 0.0f));
        hta::FloatProperty::At(reinterpret_cast<std::uintptr_t>(&hta::Chassis::At(chassis)->vehicleFuelProperty))->Set(value);
        return true;
    }

    // A service list item's price of amount whole units at unitPrice, as the item prices them: the units' price
    // rounded by the game's RoundPrice. -1 for more units than an item can have, or a price past the int range.
    std::int32_t WorkshopService::GetUnitsPrice(float unitPrice, float amount)
    {
        constexpr float MaximumUnits = 16777216.0f;  // 2^24: every whole number up to it is a float
        if (!(amount >= 0.0f && amount <= MaximumUnits))
        {
            return -1;
        }
        // the item's units are an int, the game rounds them to the nearest (fistp)
        const std::int32_t price = hta::Workshop::RoundPrice(std::nearbyint(amount) * unitPrice);
        return price >= 0 ? price : -1;  // fistp gives the lowest int for a float past the range
    }

    // the chassis: its unit price as the repair list's item of the truck takes it (the workshop's for the player's
    // truck, which the vehicle is for the call; below 0 as 0); another part: what its full repair costs while it
    // misses just amount (the engine's own price of it)
    std::int32_t WorkshopService::GetRepairPrice(std::uintptr_t workshop, std::uintptr_t vehicle, const char* slotName,
                                                 float amount)
    {
        hta::Workshop& shop = *hta::Workshop::At(workshop);
        if (IsChassisSlot(slotName))
        {
            if (GetChassis(vehicle) == 0)
            {
                return -1;
            }
            const PlayerVehicle::Loan playerVehicle(EngineObject::At(vehicle)->GetId());
            if (!playerVehicle.HasPlayer())
            {
                return -1;
            }
            return GetUnitsPrice(std::max(shop.GetChassisRepairUnitPrice(), 0.0f), amount);
        }
        const std::uintptr_t part = FindPart(vehicle, slotName);
        if (part == 0 || !EngineObject::At(part)->IsKindOf(VehiclePart))
        {
            return -1;
        }
        // the engine prices the part as it is: for the call it misses just amount
        hta::VehiclePart& game = *hta::VehiclePart::At(part);
        const float health = game.partHealth;
        game.partHealth = std::max(game.partMaxHealth - std::max(amount, 0.0f), 0.0f);
        const std::int32_t price = shop.GetPartRepairPrice(&game);
        game.partHealth = health;
        return price;
    }

    // shells at the price of the gun's shell prototype (a CompoundGun's: its first gun's)
    std::int32_t WorkshopService::GetRechargePrice(std::uintptr_t gun, float amount)
    {
        if (gun == 0)
        {
            return -1;
        }
        std::uintptr_t shooter = 0;
        if (EngineObject::At(gun)->IsKindOf(EngineClasses::Gun))
        {
            shooter = gun;
        }
        else if (EngineObject::At(gun)->IsKindOf(EngineClasses::CompoundGun))
        {
            hta::ForEachObject(hta::CompoundGun::At(gun)->guns, hta::MaximumParts, [&](std::uintptr_t child) {
                if (shooter == 0)
                {
                    shooter = child;
                }
            });
        }
        if (shooter == 0)
        {
            return -1;
        }
        const std::int32_t shellPrototypeId = hta::Gun::At(shooter)->shellPrototypeId;
        const std::uintptr_t prototype = shellPrototypeId >= 0 ? ObjContainerHooks::GetPrototype(shellPrototypeId) : 0;
        if (prototype == 0)
        {
            return -1;
        }
        const std::int32_t unitPrice = std::max(hta::PrototypeInfo::At(prototype)->GetPrice(), 0);
        return GetUnitsPrice(static_cast<float>(unitPrice), amount);
    }

    std::int32_t WorkshopService::GetPrice(std::uintptr_t town, std::uintptr_t vehicle,
                                           EngineProtocolWorkshopService service, const char* slotName,
                                           std::uintptr_t gun, float amount)
    {
        const std::uintptr_t workshop = WorkshopHooks::FindWorkshop(town);
        if (workshop == 0 || !ObjContainerHooks::IsVehicle(vehicle) || !(amount >= 0.0f))
        {
            return -1;
        }
        switch (service)
        {
        case EngineProtocolWorkshopService_Repair:
            return GetRepairPrice(workshop, vehicle, slotName, amount);
        case EngineProtocolWorkshopService_Refuel:
            return GetUnitsPrice(static_cast<float>(hta::Workshop::FuelUnitPrice), amount);
        case EngineProtocolWorkshopService_Recharge:
            return GetRechargePrice(gun, amount);
        case EngineProtocolWorkshopService_Skin:
            return hta::Workshop::SkinPrice;
        default:
            return -1;
        }
    }
}
