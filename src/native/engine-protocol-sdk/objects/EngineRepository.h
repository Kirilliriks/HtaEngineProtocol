// EngineRepository.h
//
// A repository of the engine: a grid of items, e.g. a vehicle's cargo (EngineVehicle::
// GetCargoRepository: what the truck carries besides its mounted guns) or its ground repository
// (the items of the chests near it while the player takes them). An item is either an amount of a
// prototype (wares, ammunition: they stack) or one object (e.g. a gun, with its own state), at a
// place of the grid. The Lua methods change it (vehicle:AddItemsToRepository,
// RemoveItemsFromRepository, CanPlaceItemsToRepository), and MoveItems moves items to another as
// the inventory window does. Used through a pointer, like EngineObject.

#pragma once

#include "truxx/Server/GeomRepository.h"
#include "truxx/Server/ItemDesc.h"
#include "EngineProtocol.h"
#include "IntSetNode.h"

#include <cstdint>
#include <string_view>
#include <vector>

// One item of a repository, copied out of the engine's record of it (hta::ItemDesc).
struct EngineRepositoryItem
{
    enum class Kind : std::int32_t
    {
        Amount = 0,  // amount of prototypeId
        Object = 1,  // the object objectId
    };

    std::int32_t prototypeId = -1;  // Amount: the prototype; Object: its prototype's resource type
    std::int32_t objectId = -1;
    std::int32_t amount = 0;
    Kind kind = Kind::Amount;
    std::int32_t column = -1;  // its place in the grid
    std::int32_t row = -1;
};

class EngineRepository
{
public:
    EngineRepository() = delete;
    EngineRepository(const EngineRepository&) = delete;
    EngineRepository& operator=(const EngineRepository&) = delete;

    static EngineRepository* At(std::uintptr_t address) { return reinterpret_cast<EngineRepository*>(address); }
    std::uintptr_t GetAddress() const { return reinterpret_cast<std::uintptr_t>(this); }

    // Its items, in its order (empty when it cannot be read).
    std::vector<EngineRepositoryItem> GetItems() const
    {
        std::vector<EngineRepositoryItem> items;
        const hta::GeomRepository& repository = *hta::GeomRepository::At(GetAddress());
        const auto begin = reinterpret_cast<std::uintptr_t>(repository.itemsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(repository.itemsEnd);
        if (begin == 0 || end < begin || (end - begin) % hta::ItemDesc::Size != 0 ||
            (end - begin) / hta::ItemDesc::Size > MaximumItems)
        {
            return items;
        }
        items.reserve((end - begin) / hta::ItemDesc::Size);
        for (std::uintptr_t address = begin; address < end; address += hta::ItemDesc::Size)
        {
            const hta::ItemDesc& item = *hta::ItemDesc::At(address);
            items.push_back({item.prototypeId, item.objectId, item.count,
                             static_cast<EngineRepositoryItem::Kind>(item.kind), item.place[0], item.place[1]});
        }
        return items;
    }

    // The chests whose items it holds (a ground repository's sources; object ids, empty when
    // none or it cannot be read). The engine gives these back when it puts what is left into a
    // new chest (EngineProtocolRepositoryOverflowEvent).
    std::vector<std::int32_t> GetChestIds() const
    {
        std::vector<std::int32_t> ids;
        hta::ForEachNode(hta::GeomRepository::At(GetAddress())->chests, MaximumItems,
                         [&](const hta::IntSetNode& node) { ids.push_back(node.value); });
        return ids;
    }

    // Up to amount of that prototype into another repository, as the inventory window's
    // repository windows move a dragged item (an object goes itself, with its affixes and
    // condition). How many moved (fewer: not that many here, or no room there); -1: it cannot.
    // Game thread.
    int MoveItems(EngineRepository& to, int prototypeId, int amount)
    {
        return EngineProtocol::GetApi().MoveRepositoryItems(this, &to, prototypeId, amount);
    }
    // Up to amount of that prototype out of it and removed from the game, as the game's
    // RemoveItemsFromRepository removes them. How many went; -1: it cannot. Game thread.
    // The windows that list its items (a shop page's views of a town's storage, the inventory window's ground) make
    // their cells anew from what it holds now: after a change of it no window made. False: not now, an item is
    // being dragged (again after it).
    bool RefreshViews()
    {
        return EngineProtocol::GetApi().RefreshRepositoryViews(this) != 0;
    }

    int RemoveItems(int prototypeId, int amount)
    {
        return EngineProtocol::GetApi().RemoveRepositoryItems(this, prototypeId, amount);
    }
    // An object lying in no repository (e.g. just made by EngineObject::LoadXml) into this one, at
    // its first free place, as a repository window takes an item. False: no room (it lies in none
    // still). Game thread.
    bool AddObject(std::int32_t objectId)
    {
        return EngineProtocol::GetApi().AddRepositoryObject(this, objectId) != 0;
    }
    // That object out of the repository it lies in and into this one (its first free place), as
    // the item windows move one. False: it lies in none, or there is no room (then it stays).
    bool MoveObjectIn(std::int32_t objectId)
    {
        return EngineProtocol::GetApi().MoveRepositoryObject(objectId, this) != 0;
    }

    static constexpr std::size_t MaximumItems = 4096;  // more: not a repository

    // The prototype of the box a full repository makes for what did not fit (a full trunk's
    // overflow) and the game's scripts make for given items, as the running build names it.
    static std::string_view GetOverflowChestPrototype()
    {
        return EngineProtocol::GetApi().GetOverflowChestPrototype();
    }
    // the radius the game asks EnginePhysicObject::FindFreePlace for, for that box by the truck
    static constexpr float OverflowChestPlaceRadius = 1.0f;
};
