// WorkshopHooks.h
//
// A town's shop (class Workshop < Building, one of its town's buildings): the wares the town trades, its
// articles (Article, by value in a std::map keyed by the ware's prototype id). Each article keeps
// its stock and the factors of its price: the dispersion factor is rolled for each game, so two
// games show different prices for the same town. These read the articles (with the prices the
// shop window shows, from the engine's own price functions) and write the stock and the factors.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class WorkshopHooks
    {
    public:
        WorkshopHooks() = delete;

        // The town's articles into articles (up to capacity); how many there are, -1 when the
        // object is not a town or it has no shop.
        static std::int32_t GetArticles(std::uintptr_t town, EngineProtocolArticle* articles, std::int32_t capacity);
        // The article of article.prototypeId: its amount, price factors and regeneration written;
        // false when there is none (or no town or shop).
        static bool SetArticle(std::uintptr_t town, const EngineProtocolArticle& article);
        // The price of one of that ware when the shop has stock of it (the stock as it is for
        // -1): playerBuys - what the player pays, else what the player gets (the engine's
        // prices, without an item's condition). -1 when the town has no shop or, for buying, no
        // article of it; selling one the shop has no article of makes it, as the game does.
        static std::int32_t GetWarePrice(std::uintptr_t town, std::int32_t prototypeId, std::int32_t stock,
                                         bool playerBuys);

        // What the shop asks (playerBuys) or gives for an item of that prototype in that condition
        // (0 .. 1), as Workshop::GetItemBuyPrice / GetItemSellPrice price one: a ware with an
        // article at its price (sold: times the condition), else the prototype's price times the
        // town's resource coefficient times the condition (sold: the item-sell-share), rounded
        // as the engine rounds it. -1 without a town, shop or prototype.
        static std::int32_t GetItemPrice(std::uintptr_t town, std::int32_t prototypeId, bool playerBuys,
                                         float condition);
        // What the town asks (playerBuys) or gives for this item object, as its trade window
        // prices it ([workshop] town-item-buy-price / town-item-sell-price: its shop's price of the
        // object itself, its affixes and condition too); -1 without the town or object, -3
        // without a shop for it. Game thread.
        static std::int32_t GetObjectPrice(std::uintptr_t town, std::int32_t objectId, bool playerBuys);

        // The workshop exchange window's deal for a cabin or basket, on any truck: part (a Cabin or
        // Basket lying in the town's storage, on no truck) goes onto vehicle as the game does it
        // ([workshop] exchange-part with a try-on truck made as the window makes one): the guns
        // and gadgets of the old part go to the town with it, the new part's own come along, the
        // truck keeps its skin, and (a basket) the trunk items whose object ids soldIds lists go to
        // the town, the rest stays. Before the deal, the window's drags between the two trucks
        // (moves, moveCount of them): the gun or gadget on vehicle's fromSlot goes onto the try-on
        // truck's toSlot (Inventory::MoveSlotPart), the new part's own one there to the town
        // ([workshop] sell-to-town), so it comes along with the new part. The town is the UI's
        // current town and the truck the player's only while it runs. No money changes. False
        // (logged) when something is not what it should be, a move cannot be made (the moved ones
        // go back) or the engine refuses it. Game thread.
        static bool ExchangePart(std::uintptr_t town, std::uintptr_t vehicle, std::uintptr_t part,
                                 const std::int32_t* soldIds, std::int32_t soldCount,
                                 const EngineProtocolSlotMove* moves = nullptr, std::int32_t moveCount = 0);
        // The exchange window's try-on truck for a cabin or basket, made for any truck as the window's
        // drag handler makes it when the part is dropped on the player's truck (make-vehicle-to-sell
        // of vehicle's prototype, its init function, clear-vehicle-to-sell, set-cabin / set-basket
        // with part: a Cabin or Basket lying in a town's storage, on no truck). Its object id; -1
        // (logged) when something is not what it should be. Game thread.
        static std::int32_t MakeTradeVehicle(std::uintptr_t vehicle, std::uintptr_t part);
        // A try-on truck of MakeTradeVehicle given up as the window's cancel gives it up: its cabin
        // or basket off (the part stays in its storage), then deleted (delete-vehicle-to-sell) with
        // whatever else it carries. False (logged) when it is no try-on truck of MakeTradeVehicle.
        static bool DeleteTradeVehicle(std::int32_t tradeVehicleId);
        // ExchangePart with a try-on truck of MakeTradeVehicle as it is (what was moved onto it
        // comes along with its part); deleted when done, kept when not. window: an exchange window
        // whose own lists give the sold trunk items (TradeWindow, its try-on truck that one), in
        // place of soldIds. Game thread.
        static bool ExchangePartWith(std::uintptr_t town, std::uintptr_t vehicle, std::int32_t tradeVehicleId,
                                     const std::int32_t* soldIds, std::int32_t soldCount, std::uintptr_t window = 0);
        // The exchange window's deal for the whole truck ([workshop] sell-trunk-items ...: the steps
        // of the game's ExchangeTruck 0x0048FB10), on a vehicle any object holds: whatever holds
        // vehicle (its parent: a team; in the game's own deal the Player) takes truck (a truck for
        // sale in the town's workshop's storage of trucks) in its place as Player::SetVehicle gives
        // the player the new truck (the old one's position, rotation, side and god mode; on the
        // ground, physics on); before it the trunk items whose object ids soldIds lists go to the
        // town, last vehicle goes to the town (its storage of trucks, with what it carries). The
        // town is the UI's current town and vehicle the player's only while it runs. No money
        // changes. window: an exchange window whose own lists give the sold trunk items
        // (TradeWindow), in place of soldIds. False (logged) when something is not what it should
        // be. Game thread.
        static bool ExchangeTruck(std::uintptr_t town, std::uintptr_t vehicle, std::uintptr_t truck,
                                  const std::int32_t* soldIds, std::int32_t soldCount, std::uintptr_t window = 0);

        // The item windows' drag of a gun or gadget of the town's shop onto a vehicle's empty slot,
        // on any truck ([inventory-ui]): the shop's window gives it (part - lying in one of the
        // town's storages - leaves it, [repository] take-amount) and the slot's window takes it
        // (SetPart on slotName with it). No money changes. False (logged) when something is not
        // what it should be (the slot holds a part, a cabin or basket slot: the exchange's); the
        // part goes back into the storage when the slot did not take it. Game thread.
        static bool BuySlotPart(std::uintptr_t town, std::uintptr_t vehicle, const char* slotName, std::uintptr_t part);
        // The other way: the part on vehicle's slotName dragged into the town's shop: the slot's
        // window gives it (SetPart with none), the shop's takes it (into the town's storage of its
        // kind, add-item, then restore-sold-item: repaired, a gun loaded full, as the shop keeps
        // what it buys). No money changes. The part's object id; -1 (logged) when there is none
        // or something is not what it should be; the part goes back on the slot when the storage
        // did not take it. Game thread.
        static std::int32_t SellSlotPart(std::uintptr_t town, std::uintptr_t vehicle, const char* slotName);
        // An item the player sells to the town's shop, dragged out of its repository (a truck's
        // trunk): it leaves the repository (as the trunk's window gives it, [repository]
        // take-amount) and the town takes it as the game's sell-to-town does: a ware into the
        // shop's stock (buy-item) and deleted, anything else into the town's storage of its kind
        // (then restore-sold-item, as the shop's window keeps what it buys). No money changes.
        // False (logged) when it is in no repository or the town does not take it (then it is
        // back where it was). Game thread.
        static bool SellItem(std::uintptr_t town, std::int32_t objectId);
        // What a town's shop does to an item it takes ([inventory-ui] restore-sold-item): a vehicle
        // repaired (its health, then each part), a vehicle part's health to its maximum, a gun
        // loaded full (its charge, a full gun's pool); any other object stays as it is. False: no
        // object, or not available in this game build. Game thread.
        static bool RestoreAsSold(std::uintptr_t object);
        // A ware the player buys from the shop's list: the shop's stock of it goes down by count
        // ([workshop] sell-wares, which also counts the player's statistic; the caller makes the
        // wares, as the shop window does). False when the stock is lower or the town has no shop
        // of it. Game thread.
        static bool SellWares(std::uintptr_t town, std::int32_t prototypeId, std::int32_t count);

        // Patches Workshop::Update's call of Article::Update and Workshop::MakeArticle (TownArticleChanged).
        static bool InstallArticleChanges(std::string& errorMessage);

        // The town's Workshop: its shop building (Town::GetShop) or else an object of that class
        // that is the town's part (its parent, or its parent's parent ...); 0 when there is none.
        static std::uintptr_t FindWorkshop(std::uintptr_t town);
        // The town's building whose prices an item of that prototype has (as Town::GetItemShop:
        // a ware, gadget or gun FindWorkshop's, a cabin, basket, truck or chassis get-vehicle-shop's);
        // 0 when there is none.
        static std::uintptr_t FindItemShop(std::uintptr_t town, std::int32_t prototypeId);

    private:
        // void __thiscall Article::Update(float seconds), ret 0x4, as Workshop::Update calls it (edi: the Workshop)
        static void __stdcall ArticleUpdateCall(std::uintptr_t article, std::uintptr_t workshop, float seconds);
        // void __thiscall Workshop::MakeArticle(int prototypeId), ret 0x4
        static void __fastcall MakeArticleHook(std::uintptr_t workshop, std::uintptr_t unused, std::int32_t prototypeId);
        // TownArticleChangedEvent for the town that workshop is the shop of (none: no event).
        static void RaiseArticleChanged(std::uintptr_t workshop, std::int32_t prototypeId);
        using MakeArticleFunction = void(__fastcall*)(std::uintptr_t workshop, std::uintptr_t unused, std::int32_t prototypeId);
        static inline std::uintptr_t originalArticleUpdate = 0;  // __stdcall (article, workshop, seconds)
        static inline MakeArticleFunction originalMakeArticle = nullptr;

        // The exchange on vehicle with the try-on truck tryOn carrying part (cabin: a Cabin, else a
        // Basket), after moves (see ExchangePart), with window (its sold trunk items; its try-on
        // truck is set to tryOn); the try-on truck is not deleted.
        static bool RunExchange(std::uintptr_t town, std::uintptr_t vehicle, std::uintptr_t tryOn, bool cabin,
                                std::uintptr_t window, const EngineProtocolSlotMove* moves, std::int32_t moveCount);
        // soldIds checked: none, or soldCount object ids
        static bool AreSoldIds(const std::int32_t* soldIds, std::int32_t soldCount);
        // The article of that ware (in its map node); 0 when there is none.
        static std::uintptr_t FindArticle(std::uintptr_t workshop, std::int32_t prototypeId);
        // The map's nodes in key order; the head (the end) is 0 when the map is empty.
        static void Read(std::uintptr_t article, EngineProtocolArticle& out);
        // the town's coefficient of a prototype's prices (Town 0x006EE080): 1 when none applies
        static float GetResourceCoefficient(std::uintptr_t town, std::uintptr_t prototype);
        // a price as the engine rounds one (0x006AA750): below 1 is 1
        static std::int32_t RoundPrice(float price);
    };
}
