// TradeWindow.cpp

#include "engine/TradeWindow.h"

#include "stdmap.h"
#include "truxx/Server/ItemDescNode.h"
#include "truxx/game/uiWindows/CharWindows/ZnayuKakProdatWnd.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Workshop.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PlayerVehicle.h"
#include "engine/WorkshopHooks.h"
#include "logging/Log.h"
#include "objects/EngineClass.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <memory>

namespace
{
    constexpr std::int32_t RefreshFlag = 0;  // trade-window-fill into the refreshed lists
    constexpr std::int32_t PlayerSide = 0;   // trade-window-sum of the player's items ...
    constexpr std::int32_t WorkshopSide = 1;  // ... and of the workshop's
    constexpr std::int32_t TruckKind = 0;    // trade-window-kind of the whole truck

    // The window as far as its lists and sums read it: zeroed, its four lists empty maps whose
    // heads are ours (the window's clear frees the engine's nodes and keeps the head).
    class StandInWindow
    {
    public:
        explicit StandInWindow(const Protocol::Workshop& data)
            : window(std::make_unique<std::uint8_t[]>(std::max<std::size_t>(data.tradeWindowSize, sizeof(hta::ZnayuKakProdatWnd)))),
              lists{data.tradeWindowSoldItems, data.tradeWindowWorkshopItemsAtOpen, data.tradeWindowPlayerItems,
                    data.tradeWindowWorkshopItems}
        {
            for (std::size_t index = 0; index < lists.size(); ++index)
            {
                hta::ItemDescNode* const head = hta::ItemDescNode::At(reinterpret_cast<std::uintptr_t>(heads[index].data()));
                head->left = head->parent = head->right = head;
                head->colour = 1;  // black
                head->isNil = 1;
                hta::StdMap* const list = hta::StdMap::At(GetList(index));
                list->head = head;
                list->size = 0;
            }
        }
        ~StandInWindow()
        {
            for (std::size_t index = 0; index < lists.size(); ++index)
            {
                hta::Workshop::TradeWindowClearItems(reinterpret_cast<void*>(GetList(index)));
            }
        }
        StandInWindow(const StandInWindow&) = delete;
        StandInWindow& operator=(const StandInWindow&) = delete;

        std::uintptr_t GetAddress() const { return reinterpret_cast<std::uintptr_t>(window.get()); }

        // the refreshed lists become the opening's (each map moved whole: its nodes point only at
        // its head), the opening's empty ones the refreshed
        void KeepAsOpening() const
        {
            SwapLists(0, 2);
            SwapLists(1, 3);
        }

    private:
        std::uintptr_t GetList(std::size_t index) const { return GetAddress() + lists[index]; }
        void SwapLists(std::size_t first, std::size_t second) const
        {
            std::uint8_t kept[hta::StdMap::Size];
            std::memcpy(kept, reinterpret_cast<void*>(GetList(first)), hta::StdMap::Size);
            std::memcpy(reinterpret_cast<void*>(GetList(first)), reinterpret_cast<void*>(GetList(second)), hta::StdMap::Size);
            std::memcpy(reinterpret_cast<void*>(GetList(second)), kept, hta::StdMap::Size);
        }

        std::unique_ptr<std::uint8_t[]> window;  // zeroed
        // the player's and the workshop's lists at the opening, then both at the last refresh
        std::array<std::uint32_t, 4> lists;
        std::array<std::array<std::byte, hta::ItemDescNode::Size>, 4> heads{};  // each an hta::ItemDescNode
    };

    std::map<std::int32_t, std::unique_ptr<StandInWindow>> windows;
    std::int32_t nextId = 1;
}

namespace Engine
{
    std::int32_t TradeWindow::Open(std::uintptr_t town, std::uintptr_t vehicle, std::int32_t tradedObjectId,
                                        std::int32_t tradeVehicleId)
    {
        const Protocol::Workshop& data = Protocol::Get().workshop;
        if (data.tradeWindowSize == 0)
        {
            Log::Write("trade window: not available in this game build");
            return 0;
        }
        // the window's workshop: the town's building that trades the traded object
        const EngineObject* const traded = EngineObject::Find(tradedObjectId);
        std::uintptr_t workshop = traded != nullptr ? WorkshopHooks::FindItemShop(town, traded->GetPrototypeId()) : 0;
        if (workshop == 0 || !EngineObject::At(workshop)->IsKindOf(EngineClasses::Workshop))
        {
            workshop = WorkshopHooks::FindWorkshop(town);
        }
        if (workshop == 0 || !ObjContainerHooks::IsVehicle(vehicle) || traded == nullptr || tradeVehicleId < 0)
        {
            Log::Write("trade window: no workshop, truck or traded object");
            return 0;
        }
        const std::int32_t kind = hta::Workshop::TradeWindowKindOf(tradedObjectId);
        // the window's code takes the player's truck ([player] get-vehicle): vehicle, while it runs
        const PlayerVehicle::Loan playerVehicle(EngineObject::At(vehicle)->GetId());
        if (!playerVehicle.HasPlayer())
        {
            Log::Write("trade window: no player");
            return 0;
        }
        // the window's fields as its opening writes them
        auto window = std::make_unique<StandInWindow>(data);
        hta::ZnayuKakProdatWnd& opening = *hta::ZnayuKakProdatWnd::At(window->GetAddress());
        opening.tradedObject = tradedObjectId;
        opening.workshop = EngineObject::At(workshop)->GetId();
        opening.workshopVehicle = tradeVehicleId;
        opening.kind = kind;
        // the opening's lists: those of a refresh now (the opening's own fill also snapshots both
        // trucks past the window's known fields, for its cancel only)
        if (hta::Workshop::TradeWindowFill(reinterpret_cast<void*>(window->GetAddress()), RefreshFlag) == 0)
        {
            Log::Write("trade window: the window lists nothing for object {} (kind {}) and truck {}",
                       tradedObjectId, kind, tradeVehicleId);
            return 0;
        }
        window->KeepAsOpening();
        const std::int32_t id = nextId++;
        windows.emplace(id, std::move(window));
        return id;
    }

    bool TradeWindow::GetPrice(std::int32_t id, std::uintptr_t vehicle, std::int32_t& price)
    {
        const auto found = windows.find(id);
        if (found == windows.end() || !ObjContainerHooks::IsVehicle(vehicle))
        {
            return false;
        }
        const PlayerVehicle::Loan playerVehicle(EngineObject::At(vehicle)->GetId());
        if (!playerVehicle.HasPlayer())
        {
            return false;
        }
        const std::uintptr_t window = found->second->GetAddress();
        if (hta::Workshop::TradeWindowFill(reinterpret_cast<void*>(window), RefreshFlag) == 0)
        {
            return false;  // a truck or the traded object is gone
        }
        const std::int32_t sold = hta::Workshop::TradeWindowSum(reinterpret_cast<void*>(window), PlayerSide);
        const std::int32_t bought = hta::Workshop::TradeWindowSum(reinterpret_cast<void*>(window), WorkshopSide);
        if (sold == -1 || bought == -1)
        {
            return false;
        }
        price = bought - sold;
        return true;
    }

    bool TradeWindow::Deal(std::int32_t id, std::uintptr_t town, std::uintptr_t vehicle)
    {
        const auto found = windows.find(id);
        if (found == windows.end())
        {
            Log::Write("trade window deal: no window {}", id);
            return false;
        }
        const std::uintptr_t window = found->second->GetAddress();
        const hta::ZnayuKakProdatWnd& trade = *hta::ZnayuKakProdatWnd::At(window);
        const std::int32_t tradeVehicleId = trade.workshopVehicle;
        if (trade.kind == TruckKind)
        {
            const EngineObject* const truck = EngineObject::Find(tradeVehicleId);
            return truck != nullptr && WorkshopHooks::ExchangeTruck(town, vehicle, truck->GetAddress(), nullptr, 0, window);
        }
        return WorkshopHooks::ExchangePartWith(town, vehicle, tradeVehicleId, nullptr, 0, window);
    }

    void TradeWindow::Close(std::int32_t id)
    {
        windows.erase(id);
    }
}
