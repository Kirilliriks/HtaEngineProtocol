// WorkshopHooks.cpp

#include "engine/WorkshopHooks.h"

#include "stdmap.h"
#include "truxx/Server/ItemDescNode.h"
#include "truxx/game/uiWindows/CharWindows/ZnayuKakProdatWnd.h"
#include "truxx/Server/Objects/ArticleNode.h"
#include "truxx/Server/Objects/ResourceCoefficientNode.h"

#include "protocol/Protocol.h"
#include "engine/UserInterface.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/Server/ResourceManager.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"
#include "truxx/Server/GeomRepository.h"
#include "truxx/Server/Objects/Article.h"
#include "truxx/Server/Objects/Workshop.h"
#include "truxx/Server/Objects/Town.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/Player.h"
#include "truxx/game/CMiracle3d.h"
#include "engine/Inventory.h"
#include "engine/ObjContainerHooks.h"
#include "engine/TownStorages.h"
#include "engine/WorkshopService.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "logging/Log.h"
#include "memory/ScopedValue.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace
{
    constexpr std::size_t MaximumCoefficients = 64;
    constexpr std::uint8_t Black = 1;  // a tree node's colour

    // a try-on truck made for a workshop's cabin or basket, by its id
    struct TradeVehicle
    {
        std::int32_t partId = -1;
        bool cabin = false;
    };
    std::map<std::int32_t, TradeVehicle> tradeVehicles;

    // a town's parts are a few levels deep at most
    constexpr int MaximumPartDepth = 4;

    // what Town::GetItemShop (0x006ED3E0) gives a building for: get-shop's ...
    inline EngineClassName Ware{"Ware"};
    inline EngineClassName Gadget{"Gadget"};
    // ... and get-vehicle-shop's
    inline EngineClassName Cabin{"Cabin"};
    inline EngineClassName Basket{"Basket"};

    // The exchange window as far as the exchanges read it: zeroed, with the sold trunk items
    // ([workshop] trade-window-sold-items: a map whose nodes are a chain to the right in key order,
    // its find needs no balance).
    class StandInWindow
    {
    public:
        StandInWindow(const Protocol::Workshop& data, const std::int32_t* soldIds, std::int32_t soldCount)
            : keys(soldIds, soldIds + soldCount),
              window(std::make_unique<std::uint8_t[]>(std::max<std::size_t>(data.tradeWindowSize, sizeof(hta::ZnayuKakProdatWnd))))
        {
            std::ranges::sort(keys);
            keys.erase(std::ranges::unique(keys).begin(), keys.end());
            nodes.resize(keys.size() + 1);  // zeroed
            const auto node = [this](std::size_t index) { return hta::ItemDescNode::At(reinterpret_cast<std::uintptr_t>(nodes[index].data())); };
            hta::ItemDescNode* const head = node(keys.size());
            head->isNil = 1;
            head->colour = Black;
            head->parent = keys.empty() ? head : node(0);
            head->left = keys.empty() ? head : node(0);
            head->right = keys.empty() ? head : node(keys.size() - 1);
            for (std::size_t index = 0; index < keys.size(); ++index)
            {
                hta::ItemDescNode* const sold = node(index);
                sold->key = keys[index];
                sold->colour = Black;
                sold->left = head;
                sold->parent = index == 0 ? head : node(index - 1);
                sold->right = index + 1 < keys.size() ? node(index + 1) : head;
            }
            hta::StdMap* const soldItems = hta::StdMap::At(GetAddress() + data.tradeWindowSoldItems);
            soldItems->head = head;
            soldItems->size = static_cast<std::uint32_t>(keys.size());
        }
        StandInWindow(const StandInWindow&) = delete;
        StandInWindow& operator=(const StandInWindow&) = delete;

        std::uintptr_t GetAddress() const { return reinterpret_cast<std::uintptr_t>(window.get()); }

    private:
        std::vector<std::int32_t> keys;
        // each an hta::ItemDescNode (a whole number of 4-byte words: every node stays aligned as the first)
        std::vector<std::array<std::byte, hta::ItemDescNode::Size>> nodes;
        std::unique_ptr<std::uint8_t[]> window;  // zeroed
    };
}

namespace Engine
{
    std::uintptr_t WorkshopHooks::FindWorkshop(std::uintptr_t town)
    {
        if (town == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town))
        {
            return 0;
        }
        if (const auto shop = reinterpret_cast<std::uintptr_t>(hta::Town::At(town)->GetShop());
            shop != 0 && EngineObject::At(shop)->IsKindOf(EngineClasses::Workshop))
        {
            return shop;
        }
        const int townId = EngineObject::At(town)->GetId();
        for (const int id : EngineObject::GetAllIds())
        {
            EngineObject* const object = EngineObject::Find(id);
            if (object == nullptr || !object->IsKindOf(EngineClasses::Workshop))
            {
                continue;
            }
            int parentId = object->GetParentId();
            for (int depth = 0; depth < MaximumPartDepth && parentId >= 0; ++depth)
            {
                if (parentId == townId)
                {
                    return object->GetAddress();
                }
                EngineObject* const parent = EngineObject::Find(parentId);
                parentId = parent != nullptr ? parent->GetParentId() : -1;
            }
        }
        return 0;
    }

    void WorkshopHooks::Read(std::uintptr_t article, EngineProtocolArticle& out)
    {
        hta::Article& game = *hta::Article::At(article);
        out = {};
        out.prototypeId = game.prototypeId;
        out.amount = game.amount;
        out.minCount = game.minCount;
        out.maxCount = game.maxCount;
        out.dispersionFactor = game.dispersionFactor;
        out.randomCoefficient = game.randomCoefficient;
        out.externalCoefficient = game.externalCoefficient;
        out.exported = game.exported != 0 ? 1 : 0;
        out.imported = game.imported != 0 ? 1 : 0;
        out.regenerates = game.amountDynamic == 1 ? 1 : 0;
        out.buyPrice = game.GetBuyPrice();
        out.sellPrice = game.GetSellPrice();
    }

    bool WorkshopHooks::InstallArticleChanges(std::string& errorMessage)
    {
        static const CodePatcher::RegisterConvention ArticleUpdateConvention{
            {CodePatcher::Register::Ecx, CodePatcher::Register::Edi}, 1};
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::InstallCall(hooks.workshopArticleUpdateCall, ArticleUpdateConvention,
                                        reinterpret_cast<const void*>(&ArticleUpdateCall), originalArticleUpdate,
                                        errorMessage) &&
               CodePatcher::Install(hooks.workshopMakeArticle, &MakeArticleHook, originalMakeArticle, errorMessage);
    }

    // Runs for every article in every update of its workshop: only the stock is compared here.
    void __stdcall WorkshopHooks::ArticleUpdateCall(std::uintptr_t article, std::uintptr_t workshop, float seconds)
    {
        using ArticleUpdateFunction = void(__stdcall*)(std::uintptr_t article, std::uintptr_t workshop, float seconds);
        const hta::Article& game = *hta::Article::At(article);
        const std::int32_t before = game.amount;
        reinterpret_cast<ArticleUpdateFunction>(originalArticleUpdate)(article, workshop, seconds);
        if (game.amount != before)
        {
            RaiseArticleChanged(workshop, game.prototypeId);
        }
    }

    void __fastcall WorkshopHooks::MakeArticleHook(std::uintptr_t workshop, std::uintptr_t unused, std::int32_t prototypeId)
    {
        const std::uint32_t before = workshop != 0 ? hta::Workshop::At(workshop)->articlesSize : 0;
        originalMakeArticle(workshop, unused, prototypeId);
        if (workshop != 0 && hta::Workshop::At(workshop)->articlesSize != before)
        {
            RaiseArticleChanged(workshop, prototypeId);
        }
    }

    void WorkshopHooks::RaiseArticleChanged(std::uintptr_t workshop, std::int32_t prototypeId)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_TownArticleChanged))
        {
            return;
        }
        // the town it is a building of: its parent, or its parent's parent ...
        EngineObject* town = nullptr;
        int parentId = EngineObject::At(workshop)->GetParentId();
        for (int depth = 0; depth < MaximumPartDepth && parentId >= 0 && town == nullptr; ++depth)
        {
            EngineObject* const parent = EngineObject::Find(parentId);
            if (parent == nullptr)
            {
                break;
            }
            if (parent->IsKindOf(EngineClasses::Town))
            {
                town = parent;
            }
            parentId = parent->GetParentId();
        }
        // the articles a town's trade uses are its shop's (FindWorkshop): another workshop's are nobody's to read
        if (town == nullptr || FindWorkshop(town->GetAddress()) != workshop)
        {
            return;
        }
        EngineProtocolTownArticleChangedEvent event{town->GetId(), reinterpret_cast<void*>(town->GetAddress()), prototypeId};
        EventDispatcher::Dispatch(EngineProtocolEvent_TownArticleChanged, &event);
    }

    std::int32_t WorkshopHooks::GetArticles(std::uintptr_t town, EngineProtocolArticle* articles, std::int32_t capacity)
    {
        const std::uintptr_t workshop = FindWorkshop(town);
        if (workshop == 0)
        {
            return -1;
        }
        hta::Workshop& game = *hta::Workshop::At(workshop);
        std::int32_t count = 0;
        // no more nodes than the map's size, whatever the memory says
        hta::ForEachNode(game.articlesHead, game.articlesSize, [&](const hta::ArticleNode& node) {
            if (articles != nullptr && count < capacity)
            {
                Read(reinterpret_cast<std::uintptr_t>(&node.article), articles[count]);
            }
            ++count;
        });
        return count;
    }

    std::uintptr_t WorkshopHooks::FindArticle(std::uintptr_t workshop, std::int32_t prototypeId)
    {
        hta::Workshop& game = *hta::Workshop::At(workshop);
        const hta::ArticleNode* const node = hta::FindNodeIf(game.articlesHead, game.articlesSize, [prototypeId](const hta::ArticleNode& candidate) {
            return hta::Article::At(reinterpret_cast<std::uintptr_t>(&candidate.article))->prototypeId == prototypeId;
        });
        return node != nullptr ? reinterpret_cast<std::uintptr_t>(&node->article) : 0;
    }

    bool WorkshopHooks::SetArticle(std::uintptr_t town, const EngineProtocolArticle& article)
    {
        const std::uintptr_t workshop = FindWorkshop(town);
        const std::uintptr_t target = workshop != 0 ? FindArticle(workshop, article.prototypeId) : 0;
        if (target == 0)
        {
            return false;
        }
        hta::Article& game = *hta::Article::At(target);
        game.amount = article.amount;
        game.dispersionFactor = article.dispersionFactor;
        game.randomCoefficient = article.randomCoefficient;
        game.externalCoefficient = article.externalCoefficient;
        game.amountDynamic = article.regenerates != 0 ? 1 : 0;
        return true;
    }

    std::int32_t WorkshopHooks::GetWarePrice(std::uintptr_t town, std::int32_t prototypeId, std::int32_t stock,
                                        bool playerBuys)
    {
        const std::uintptr_t workshop = FindWorkshop(town);
        if (workshop == 0 || prototypeId < 0)
        {
            return -1;
        }
        std::uintptr_t article = FindArticle(workshop, prototypeId);
        if (article == 0 && !playerBuys)
        {
            // the shop's own sell price makes the article from the prototype, as a sale does
            hta::Workshop::At(workshop)->GetWareSellPrice(prototypeId);
            article = FindArticle(workshop, prototypeId);
        }
        if (article == 0)
        {
            return -1;
        }
        hta::Article& game = *hta::Article::At(article);
        const auto price = [&game, playerBuys] { return playerBuys ? game.GetBuyPrice() : game.GetSellPrice(); };
        if (stock < 0)
        {
            return price();
        }
        // the price follows the stock: for a while the article has that stock
        const std::int32_t amount = game.amount;
        game.amount = stock;
        const std::int32_t result = price();
        game.amount = amount;
        return result;
    }

    std::int32_t WorkshopHooks::RoundPrice(float price)
    {
        return price < 1.0f ? 1 : static_cast<std::int32_t>(std::lrint(price));
    }

    // the coefficients' std::map in key order (the engine takes the first that applies)
    float WorkshopHooks::GetResourceCoefficient(std::uintptr_t town, std::uintptr_t prototype)
    {
        hta::ResourceManager* const manager = hta::ResourceManager::Instance();
        if (manager == nullptr)
        {
            return 1.0f;
        }
        const std::int32_t type = hta::PrototypeInfo::At(prototype)->resourceType;
        const hta::ResourceCoefficientNode* const node = hta::FindNodeIf(
            hta::Town::At(town)->resourceCoefficients, MaximumCoefficients,
            [manager, type](const hta::ResourceCoefficientNode& candidate) { return manager->IsKindOf(type, candidate.resourceType); });
        return node != nullptr ? node->coefficient : 1.0f;
    }

    // the building whose prices an item of the prototype has, as Town::GetItemShop chooses it
    std::uintptr_t WorkshopHooks::FindItemShop(std::uintptr_t town, std::int32_t prototypeId)
    {
        const EngineClass itemClass(prototypeId >= 0 ? ObjContainerHooks::GetPrototypeClass(prototypeId) : 0);
        if (!itemClass.IsValid())
        {
            return 0;
        }
        if (itemClass.IsKindOf(Ware) || itemClass.IsKindOf(Gadget) || itemClass.IsKindOf(EngineClasses::Gun) ||
            itemClass.IsKindOf(EngineClasses::CompoundGun))
        {
            return FindWorkshop(town);
        }
        if (town == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town) ||
            !(itemClass.IsKindOf(Cabin) || itemClass.IsKindOf(Basket) || itemClass.IsKindOf(EngineClasses::Vehicle) ||
              itemClass.IsKindOf(EngineClasses::Chassis)))
        {
            return 0;
        }
        const auto shop = reinterpret_cast<std::uintptr_t>(hta::Town::At(town)->GetVehicleShop());
        return shop != 0 && EngineObject::At(shop)->IsKindOf(EngineClasses::Workshop) ? shop : 0;
    }

    std::int32_t WorkshopHooks::GetItemPrice(std::uintptr_t town, std::int32_t prototypeId, bool playerBuys,
                                        float condition)
    {
        const std::uintptr_t workshop = FindItemShop(town, prototypeId);
        const std::uintptr_t prototype = prototypeId >= 0 ? ObjContainerHooks::GetPrototype(prototypeId) : 0;
        if (workshop == 0 || prototype == 0)
        {
            return -1;
        }
        const Protocol& data = Protocol::Get();
        const float itemCondition = std::clamp(condition, 0.0f, 1.0f);
        if (const std::uintptr_t article = FindArticle(workshop, prototypeId); article != 0)
        {
            if (playerBuys)
            {
                return hta::Article::At(article)->GetBuyPrice();
            }
            const std::int32_t price = hta::Article::At(article)->GetSellPrice();
            return RoundPrice(static_cast<float>(price) * itemCondition);
        }
        const auto prototypePrice = static_cast<float>(hta::PrototypeInfo::At(prototype)->GetPrice());
        const std::int32_t own = RoundPrice(GetResourceCoefficient(town, prototype) * itemCondition * prototypePrice);
        if (playerBuys)
        {
            return own;
        }
        return RoundPrice(static_cast<float>(own) * EngineMemory::Read<float>(data.workshop.itemSellShareVariable));
    }

    std::int32_t WorkshopHooks::GetObjectPrice(std::uintptr_t town, std::int32_t objectId, bool playerBuys)
    {
        if (town == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town) || objectId < 0)
        {
            return -1;
        }
        const std::int32_t townId = EngineObject::At(town)->GetId();
        return playerBuys ? hta::Workshop::TownItemBuyPrice(townId, objectId) : hta::Workshop::TownItemSellPrice(townId, objectId);
    }

    std::int32_t WorkshopHooks::MakeTradeVehicle(std::uintptr_t vehicle, std::uintptr_t part)
    {
        if (vehicle == 0 || part == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("workshop try-on truck: no truck or part");
            return -1;
        }
        const bool cabin = EngineObject::At(part)->IsKindOf(Cabin);
        if (!cabin && !EngineObject::At(part)->IsKindOf(Basket))
        {
            Log::Write("workshop try-on truck: object {} is no cabin or basket", EngineObject::At(part)->GetId());
            return -1;
        }
        // as the window's drag handler makes it for that part
        const auto tryOn = reinterpret_cast<std::uintptr_t>(hta::Workshop::MakeVehicleToSell(EngineObject::At(vehicle)->GetPrototypeId()));
        if (tryOn == 0)
        {
            Log::Write("workshop try-on truck: none made for object {}", EngineObject::At(vehicle)->GetId());
            return -1;
        }
        hta::Vehicle::At(tryOn)->InitVehicleToSell();
        hta::Workshop::ClearVehicleToSell(hta::Vehicle::At(tryOn));
        hta::Vehicle& truck = *hta::Vehicle::At(tryOn);
        hta::VehiclePart* const body = hta::VehiclePart::At(part);
        cabin ? truck.SetCabin(body) : truck.SetBasket(body);
        const std::int32_t tryOnId = EngineObject::At(tryOn)->GetId();
        tradeVehicles[tryOnId] = {EngineObject::At(part)->GetId(), cabin};
        return tryOnId;
    }

    bool WorkshopHooks::DeleteTradeVehicle(std::int32_t tradeVehicleId)
    {
        const auto found = tradeVehicles.find(tradeVehicleId);
        if (found == tradeVehicles.end())
        {
            Log::Write("workshop try-on truck: object {} is none", tradeVehicleId);
            return false;
        }
        const TradeVehicle tradeVehicle = found->second;
        tradeVehicles.erase(found);
        const std::uintptr_t tryOn = ObjContainerHooks::FindObject(tradeVehicleId);
        if (tryOn == 0 || !EngineObject::At(tryOn)->IsKindOf(EngineClasses::Vehicle))
        {
            return true;  // gone already
        }
        // its part off first, as the window's cancel takes it off: the part stays in its storage
        const std::uintptr_t part = ObjContainerHooks::FindObject(tradeVehicle.partId);
        if (part != 0 && EngineObject::At(part)->GetParentId() == tradeVehicleId)
        {
            hta::Vehicle::At(tryOn)->SetPart(
                tradeVehicle.cabin ? &hta::Workshop::CabinSlotName() : &hta::Workshop::BasketSlotName(), nullptr, 0);
        }
        hta::Workshop::DeleteVehicleToSell(tradeVehicleId);
        return true;
    }

    bool WorkshopHooks::AreSoldIds(const std::int32_t* soldIds, std::int32_t soldCount)
    {
        if (soldCount < 0 || (soldCount > 0 && soldIds == nullptr))
        {
            Log::Write("workshop exchange: no sold items");
            return false;
        }
        return true;
    }

    bool WorkshopHooks::ExchangePartWith(std::uintptr_t town, std::uintptr_t vehicle, std::int32_t tradeVehicleId,
                                    const std::int32_t* soldIds, std::int32_t soldCount, std::uintptr_t window)
    {
        const auto found = tradeVehicles.find(tradeVehicleId);
        const std::uintptr_t tryOn = ObjContainerHooks::FindObject(tradeVehicleId);
        if (found == tradeVehicles.end() || tryOn == 0)
        {
            Log::Write("workshop exchange: object {} is no try-on truck", tradeVehicleId);
            return false;
        }
        if (Protocol::Get().workshop.tradeWindowSize == 0 || (window == 0 && !AreSoldIds(soldIds, soldCount)))
        {
            return false;
        }
        std::optional<StandInWindow> own;  // the sold items' window when none is given
        if (window == 0)
        {
            window = own.emplace(Protocol::Get().workshop, soldIds, soldCount).GetAddress();
        }
        if (!RunExchange(town, vehicle, tryOn, found->second.cabin, window, nullptr, 0))
        {
            return false;
        }
        // its part is the truck's now, what it had there the town's
        tradeVehicles.erase(found);
        hta::Workshop::DeleteVehicleToSell(tradeVehicleId);
        return true;
    }

    bool WorkshopHooks::ExchangePart(std::uintptr_t town, std::uintptr_t vehicle, std::uintptr_t part,
                                const std::int32_t* soldIds, std::int32_t soldCount,
                                const EngineProtocolSlotMove* moves, std::int32_t moveCount)
    {
        if (part == 0 || vehicle == 0)
        {
            Log::Write("workshop exchange: no truck or part");
            return false;
        }
        const std::int32_t tryOnId = MakeTradeVehicle(vehicle, part);
        const std::uintptr_t tryOn = tryOnId >= 0 ? ObjContainerHooks::FindObject(tryOnId) : 0;
        if (tryOn == 0)
        {
            return false;
        }
        const bool cabin = EngineObject::At(part)->IsKindOf(Cabin);
        if (Protocol::Get().workshop.tradeWindowSize == 0 || !AreSoldIds(soldIds, soldCount))
        {
            DeleteTradeVehicle(tryOnId);
            return false;
        }
        const StandInWindow window(Protocol::Get().workshop, soldIds, soldCount);
        if (!RunExchange(town, vehicle, tryOn, cabin, window.GetAddress(), moves, moveCount))
        {
            DeleteTradeVehicle(tryOnId);  // the part back in its storage
            return false;
        }
        tradeVehicles.erase(tryOnId);
        hta::Workshop::DeleteVehicleToSell(tryOnId);
        return true;
    }

    bool WorkshopHooks::RunExchange(std::uintptr_t town, std::uintptr_t vehicle, std::uintptr_t tryOn, bool cabin,
                               std::uintptr_t window, const EngineProtocolSlotMove* moves, std::int32_t moveCount)
    {
        if (town == 0 || vehicle == 0 || window == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town) ||
            !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) || moveCount < 0 ||
            (moveCount > 0 && moves == nullptr))
        {
            Log::Write("workshop exchange: no town, truck, window or moves");
            return false;
        }
        for (std::int32_t index = 0; index < moveCount; ++index)
        {
            if (moves[index].fromSlot == nullptr || moves[index].toSlot == nullptr ||
                !Inventory::IsSlotItem(WorkshopService::GetPart(vehicle, moves[index].fromSlot)))
            {
                Log::Write("workshop exchange: object {} has no gun or gadget to move on slot '{}'",
                           EngineObject::At(vehicle)->GetId(),
                           moves[index].fromSlot != nullptr ? moves[index].fromSlot : "");
                return false;
            }
        }
        hta::Player* const player = hta::Player::Instance();
        const std::uintptr_t manager = UserInterface::GetManager();
        if (player == nullptr || manager == 0)
        {
            Log::Write("workshop exchange: no player or UI manager");
            return false;
        }

        // the window as far as the exchange reads it: the try-on truck and the sold trunk items
        hta::ZnayuKakProdatWnd::At(window)->workshopVehicle = EngineObject::At(tryOn)->GetId();

        bool done = false;
        {
            // the exchange takes the player's truck and the UI's town
            const ScopedValue playerVehicle(reinterpret_cast<std::uintptr_t>(&player->vehicleId), EngineObject::At(vehicle)->GetId());
            const ScopedValue currentTown(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(manager)->currentTown), EngineObject::At(town)->GetId());
            // the window's drags from the truck onto the try-on truck: the new part's own part on
            // that slot goes to the town first (the window gives it back to the shop)
            std::int32_t moved = 0;
            for (; moved < moveCount; ++moved)
            {
                const EngineProtocolSlotMove& move = moves[moved];
                if (const std::uintptr_t own = WorkshopService::GetPart(tryOn, move.toSlot); Inventory::IsSlotItem(own))
                {
                    Inventory::SetSlotPart(tryOn, move.toSlot, 0);
                    if (!hta::Workshop::SellToTown(reinterpret_cast<void*>(window), EngineObject::At(own)->GetId()))
                    {
                        Log::Write("workshop exchange: the town did not take object {} off the new part's '{}'",
                                   EngineObject::At(own)->GetId(), move.toSlot);
                    }
                }
                if (!Inventory::MoveSlotPart(vehicle, move.fromSlot, tryOn, move.toSlot))
                {
                    break;
                }
            }
            if (moved == moveCount)
            {
                done = hta::Workshop::ExchangePart(reinterpret_cast<void*>(window),
                                                    cabin ? &hta::Workshop::CabinSlotName() : &hta::Workshop::BasketSlotName());
            }
            if (!done)
            {
                // the moved ones back onto the truck
                for (std::int32_t back = moved - 1; back >= 0; --back)
                {
                    Inventory::MoveSlotPart(tryOn, moves[back].toSlot, vehicle, moves[back].fromSlot);
                }
            }
        }
        if (!done)
        {
            Log::Write("workshop exchange: the engine refused object {}'s {} from try-on truck {} (or a move)",
                       EngineObject::At(vehicle)->GetId(), cabin ? "cabin" : "basket", EngineObject::At(tryOn)->GetId());
        }
        return done;
    }

    bool WorkshopHooks::BuySlotPart(std::uintptr_t town, std::uintptr_t vehicle, const char* slotName, std::uintptr_t part)
    {
        if (town == 0 || vehicle == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town) ||
            !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) || !Inventory::IsSlotItem(part) ||
            !Inventory::IsTradedSlot(slotName))
        {
            Log::Write("workshop slot trade: no town, truck, gun or gadget, or not a slot of one");
            return false;
        }
        const std::int32_t partId = EngineObject::At(part)->GetId();
        if (WorkshopService::GetPart(vehicle, slotName) != 0)
        {
            Log::Write("workshop slot trade: slot '{}' of object {} holds a part already", slotName,
                       EngineObject::At(vehicle)->GetId());
            return false;
        }
        // the shop's window: the item lies in its repository, one of the town's storages
        const auto repository = reinterpret_cast<std::uintptr_t>(hta::Obj::At(part)->parentRepository);
        EngineProtocolStorageKind kind = EngineProtocolStorageKind_Count;
        for (std::int32_t index = 0; index < EngineProtocolStorageKind_Count && repository != 0; ++index)
        {
            if (TownStorages::GetStorage(town, static_cast<EngineProtocolStorageKind>(index)) == repository)
            {
                kind = static_cast<EngineProtocolStorageKind>(index);
            }
        }
        if (kind == EngineProtocolStorageKind_Count || Inventory::TakeOut(partId) != repository)
        {
            Log::Write("workshop slot trade: object {} is in none of the town's storages", partId);
            return false;
        }
        // the slot's window
        Inventory::SetSlotPart(vehicle, slotName, part);
        if (WorkshopService::GetPart(vehicle, slotName) != part)
        {
            Log::Write("workshop slot trade: slot '{}' of object {} did not take object {}", slotName,
                       EngineObject::At(vehicle)->GetId(), partId);
            TownStorages::PutIntoStorage(town, partId, kind, -1, -1);
            return false;
        }
        return true;
    }

    std::int32_t WorkshopHooks::SellSlotPart(std::uintptr_t town, std::uintptr_t vehicle, const char* slotName)
    {
        if (town == 0 || vehicle == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town) ||
            !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) || !Inventory::IsTradedSlot(slotName))
        {
            Log::Write("workshop slot trade: no town or truck, or not a slot of a gun or gadget");
            return -1;
        }
        const std::uintptr_t part = WorkshopService::GetPart(vehicle, slotName);
        if (!Inventory::IsSlotItem(part))
        {
            Log::Write("workshop slot trade: slot '{}' of object {} holds no gun or gadget", slotName,
                       EngineObject::At(vehicle)->GetId());
            return -1;
        }
        const std::int32_t partId = EngineObject::At(part)->GetId();
        // the slot's window gives it ...
        Inventory::SetSlotPart(vehicle, slotName, 0);
        if (WorkshopService::GetPart(vehicle, slotName) != 0)
        {
            Log::Write("workshop slot trade: slot '{}' of object {} kept object {}", slotName,
                       EngineObject::At(vehicle)->GetId(), partId);
            return -1;
        }
        // ... and the shop's takes it, as it keeps what it buys
        if (!TownStorages::PutIntoStorage(town, partId, static_cast<EngineProtocolStorageKind>(-1), -1, -1))
        {
            Inventory::SetSlotPart(vehicle, slotName, part);
            return -1;
        }
        if (!RestoreAsSold(part))
        {
            Log::Write("workshop slot trade: object {} is in the storage, not restored as the shop does", partId);
        }
        return partId;
    }

    bool WorkshopHooks::SellItem(std::uintptr_t town, std::int32_t objectId)
    {
        if (town == 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town) || EngineObject::Find(objectId) == nullptr)
        {
            Log::Write("workshop item sale: no town or object {}", objectId);
            return false;
        }
        const std::uintptr_t manager = UserInterface::GetManager();
        if (manager == 0)
        {
            Log::Write("workshop item sale: no UI manager");
            return false;
        }
        // the trunk's window gives it ...
        const std::uintptr_t repository = Inventory::TakeOut(objectId);
        if (repository == 0)
        {
            Log::Write("workshop item sale: object {} lies in no repository", objectId);
            return false;
        }
        // ... and the town takes it (the sale reads the UI's town)
        bool sold = false;
        {
            const ScopedValue currentTown(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(manager)->currentTown), EngineObject::At(town)->GetId());
            sold = hta::Workshop::SellToTown(nullptr, objectId);
        }
        if (!sold)
        {
            Log::Write("workshop item sale: the town did not take object {}", objectId);
            Inventory::PutIn(repository, objectId);
            return false;
        }
        // not a ware (deleted): it lies in the storage, as the shop keeps what it buys
        if (EngineObject* const item = EngineObject::Find(objectId);
            item != nullptr && item->GetParentRepository() != nullptr)
        {
            RestoreAsSold(item->GetAddress());
        }
        return true;
    }

    bool WorkshopHooks::RestoreAsSold(std::uintptr_t object)
    {
        if (object == 0)
        {
            return false;
        }
        hta::Workshop::RestoreSoldItem(hta::Obj::At(object));
        return true;
    }

    bool WorkshopHooks::SellWares(std::uintptr_t town, std::int32_t prototypeId, std::int32_t count)
    {
        const std::uintptr_t shop = town != 0 && count > 0 ? FindItemShop(town, prototypeId) : 0;
        if (shop == 0 || !EngineObject::At(shop)->IsKindOf(EngineClasses::Workshop))
        {
            Log::Write("workshop wares: no shop of prototype {} in the town", prototypeId);
            return false;
        }
        return hta::Workshop::At(shop)->SellWares(prototypeId, count);
    }

    bool WorkshopHooks::ExchangeTruck(std::uintptr_t town, std::uintptr_t vehicle, std::uintptr_t truck,
                                 const std::int32_t* soldIds, std::int32_t soldCount, std::uintptr_t window)
    {
        const Protocol& gameData = Protocol::Get();
        const Protocol::Workshop& data = gameData.workshop;
        if (data.tradeWindowSize == 0)
        {
            Log::Write("workshop truck exchange: not available in this game build");
            return false;
        }
        if (town == 0 || vehicle == 0 || truck == 0 || vehicle == truck ||
            !EngineObject::At(town)->IsKindOf(EngineClasses::Town) ||
            !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ||
            !EngineObject::At(truck)->IsKindOf(EngineClasses::Vehicle) || (window == 0 && !AreSoldIds(soldIds, soldCount)))
        {
            Log::Write("workshop truck exchange: no town, trucks or sold items");
            return false;
        }
        const std::int32_t vehicleId = EngineObject::At(vehicle)->GetId();
        const std::int32_t truckId = EngineObject::At(truck)->GetId();
        // the window's workshop: the town's that sells trucks; the truck lies in its storage of them
        const std::uintptr_t shop = FindItemShop(town, EngineObject::At(truck)->GetPrototypeId());
        const std::uintptr_t storage =
            shop != 0 && EngineObject::At(shop)->IsKindOf(EngineClasses::Workshop)
                ? reinterpret_cast<std::uintptr_t>(hta::Workshop::At(shop)->GetStorage(data.vehiclesStorageKind))
                : 0;
        if (storage == 0 || reinterpret_cast<std::uintptr_t>(EngineObject::At(truck)->GetParentRepository()) != storage)
        {
            Log::Write("workshop truck exchange: object {} is no truck for sale of the town's workshop", truckId);
            return false;
        }
        // what holds the truck (the game's: the Player; Player::SetVehicle is its part of the deal)
        hta::Obj* const holder = hta::Obj::At(vehicle)->GetParent();
        if (holder == nullptr)
        {
            Log::Write("workshop truck exchange: object {} is held by nothing", vehicleId);
            return false;
        }
        hta::Player* const player = hta::Player::Instance();
        const std::uintptr_t manager = UserInterface::GetManager();
        if (player == nullptr || manager == 0)
        {
            Log::Write("workshop truck exchange: no player or UI manager");
            return false;
        }

        // the window as far as the deal reads it: the workshop, its truck and the sold trunk items
        std::optional<StandInWindow> own;  // the sold items' window when none is given
        if (window == 0)
        {
            window = own.emplace(data, soldIds, soldCount).GetAddress();
        }
        hta::ZnayuKakProdatWnd& trade = *hta::ZnayuKakProdatWnd::At(window);
        trade.workshop = EngineObject::At(shop)->GetId();
        trade.workshopVehicle = truckId;
        hta::Vehicle& oldTruck = *hta::Vehicle::At(vehicle);
        hta::Vehicle& newTruck = *hta::Vehicle::At(truck);
        bool sold = false;
        {
            // the deal's sales take the player's truck and the UI's town
            const ScopedValue playerVehicle(reinterpret_cast<std::uintptr_t>(&player->vehicleId), vehicleId);
            const ScopedValue currentTown(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(manager)->currentTown), EngineObject::At(town)->GetId());
            // 1. the trunk items sold
            if (const hta::VehiclePart* const basket =
                    oldTruck.FindPart(&hta::Workshop::BasketSlotName());
                basket != nullptr && basket->id != -1)
            {
                hta::Workshop::SellTrunkItems(reinterpret_cast<void*>(window));
            }
            // 2. the truck out of the storage
            hta::GeomRepository::At(storage)->RemoveObject(truckId);
            // 3. Player::SetVehicle(truck, false), with the holder in the Player's place
            holder->RemoveChild(&oldTruck);
            newTruck.SetPhysicsEnabled(true);
            holder->AddChild(&newTruck);
            alignas(16) float position[4] = {};
            alignas(16) float rotation[4] = {};
            newTruck.SetPosition(oldTruck.GetPosition(position));
            newTruck.SetRotation(oldTruck.GetRotation(rotation));
            newTruck.SetBelong(oldTruck.belong);
            newTruck.godMode = oldTruck.godMode;
            oldTruck.godMode = 0;
            // 4. on the ground where the old one stood
            newTruck.SetGamePositionOnGround(oldTruck.GetPosition(position), true, 0);
            newTruck.NotifyPlaced(0);
            // 5. the old truck to the town
            sold = hta::Workshop::SellToTown(reinterpret_cast<void*>(window), vehicleId);
        }
        if (!sold)
        {
            Log::Write("workshop truck exchange: the town did not take the old truck {}", vehicleId);
        }
        return true;
    }
}
