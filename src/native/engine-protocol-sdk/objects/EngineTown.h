// EngineTown.h
//
// A town of the level (class Town, data\gamedata\gameobjects\towns.xml; e.g. r1m1's "TheTown",
// "TheGloohoe"): its gate and its two flags the level scripts set. The town opens its gate for the
// player's truck (the player honks inside the town's <name>_enter location: the truck is driven
// in under a cinematic) and closes it once the truck has passed; the gate blocks in every state
// but Open. That happens only in the game of the player who drives in (TownGateEvent,
// TownEnteringEvent tell of it; CanLetVehicleIn / LetVehicleIn do it for any vehicle). The engine keeps no list
// of its towns (it walks the object table for objects of class Town), so neither does this:
// GetAll / FindByName walk it the same way. Its shop (a Workshop, a part of the town) trades the
// town's wares: GetArticles / SetArticle read and write them. Used through a pointer, see
// EngineObject.
//
//     if (EngineTown* town = EngineTown::FindByName("TheTown"))
//         town->SetGateState(EngineTown::GateState::Opening);

#pragma once

#include "m3d/SceneNode.h"
#include "truxx/Server/Objects/Town.h"
#include "EngineProtocol.h"
#include "objects/EngineObject.h"
#include "objects/EngineRepository.h"
#include "objects/EngineVehicle.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

class EngineTown : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::Town;

    enum class GateState : std::int32_t
    {
        Closed = EngineProtocolTownGateState_Closed,
        Opening = EngineProtocolTownGateState_Opening,  // its animation plays; still blocks
        Open = EngineProtocolTownGateState_Open,
        Closing = EngineProtocolTownGateState_Closing,  // its animation plays; blocks
    };

    // The town with this id; null when there is none or it is not one.
    static EngineTown* Find(int objectId) { return FindAs<EngineTown>(objectId); }
    // The town of this object name (e.g. "TheTown"); null when there is none. Game thread.
    static EngineTown* FindByName(std::string_view name);
    // Every town of the level. Game thread; the pointers are valid inside the caller's callback.
    static std::vector<EngineTown*> GetAll();
    // Whether the leave of the town of that object name in that level asks the level's scripts (Lua
    // SetConditionalClosingForTown, saved with the game): its leave button raises the town's leave question
    // instead of leaving. Nothing when the town dialog is not there or not set up.
    static std::optional<bool> IsLeaveAsked(const std::string& townName, const std::string& levelName);
    // ... set or cleared. False when it cannot.
    static bool SetLeaveAsked(const std::string& townName, const std::string& levelName, bool asked);

    // The town has a gate (towns.xml GateModelFile); without one the gate state does nothing.
    bool HasGate() const { return Game().gateNode != nullptr; }
    GateState GetGateState() const
    {
        return static_cast<GateState>(Game().gateState);
    }
    // Seconds into the gate's opening or closing animation (saved as "GateTime").
    float GetGateTime() const { return Game().gateTime; }
    // The town opens its gate when the player honks at it (Lua GetOpenGateToPlayer).
    bool LetsPlayerIn() const { return Game().letsPlayerIn != 0; }
    // Lua SetRuined (e.g. r1m1's Gloohoe once it is destroyed).
    bool IsRuined() const { return Game().ruined != 0; }

    // Opening / Closing: the gate's animation, as the town does it for the player's truck
    // (nothing when it already opens or is open, closes or is closed). Open / Closed: there at
    // once, as a loaded game puts it. False when the town has no gate.
    bool SetGateState(GateState state)
    {
        return EngineProtocol::GetApi().SetTownGateState(this, static_cast<EngineProtocolTownGateState>(state)) != 0;
    }
    // As Lua town:SetOpenGateToPlayer / town:SetRuined do it.
    bool SetLetsPlayerIn(bool letsIn) { return EngineProtocol::GetApi().SetTownLetsPlayerIn(this, letsIn ? 1 : 0) != 0; }
    bool SetRuined(bool ruined) { return EngineProtocol::GetApi().SetTownRuined(this, ruined ? 1 : 0) != 0; }

    // Whether the town would let this vehicle in now, by the checks it makes when the player
    // honks (alive, inside <name>_enter, LetsPlayerIn, a friendly side), for any vehicle (the
    // horn takes only a player-controlled one), with or without a gate, whatever is on its path.
    bool CanLetVehicleIn(const EngineVehicle& vehicle) const
    {
        return EngineProtocol::GetApi().CanTownLetVehicleIn(const_cast<EngineTown*>(this),
                                                            const_cast<EngineVehicle*>(&vehicle)) != 0;
    }
    // The HUD's horn icon set as the vehicle (the player's truck) stands now: on for the town whose
    // <town>_enter contains it, off for the others (null: all off). The towns turn it off only when a
    // player-controlled vehicle leaves: one removed or replaced there leaves it on.
    static bool RefreshNearbyTownIcon(EngineVehicle* vehicle)
    {
        return EngineProtocol::GetApi().RefreshNearbyTownIcon(vehicle) != 0;
    }
    // The same checks but the vehicle's place: whether the town would take this vehicle at all
    // (e.g. one that drove through the open gate behind another).
    bool WouldLetVehicleIn(const EngineVehicle& vehicle) const
    {
        return EngineProtocol::GetApi().TownWouldLetVehicleIn(const_cast<EngineTown*>(this),
                                                              const_cast<EngineVehicle*>(&vehicle)) != 0;
    }
    // The world position of the town's gate (its scene node); nothing without a gate.
    std::optional<Vector3> GetGatePosition() const
    {
        const hta::SceneNode* const node = Game().gateNode;
        if (node == nullptr)
        {
            return std::nullopt;
        }
        return Vector3{node->worldPosition[0], node->worldPosition[1], node->worldPosition[2]};
    }
    // Lets the vehicle in as the town does the player's truck (no TownEnteringEvent; the gate's
    // TownGateEvent unless it opens already): the gate opens, the vehicle is driven in under the
    // entry cinematic, the town's window opens at its end. False when a vehicle is on its path.
    bool LetVehicleIn(EngineVehicle& vehicle) { return EngineProtocol::GetApi().LetVehicleIntoTown(this, &vehicle) != 0; }
    // The vehicle driven along the town's entry (entering) or exit path as the town's own drive does,
    // without the cinematic and the gate.
    bool DriveVehicleOnPath(EngineVehicle& vehicle, bool entering)
    {
        return EngineProtocol::GetApi().DriveVehicleOnTownPath(this, &vehicle, entering ? 1 : 0) != 0;
    }
    // The town's window opened as an entry's end opens it (shown in the next frames), e.g. after a
    // blocked TownLeaveAskedEvent: the leave button hides it all the same.
    bool ShowWindow() { return EngineProtocol::GetApi().ShowTownWindow(this) != 0; }
    // The game's end of the player's entry, its truck already inside: the town's window (in the next
    // frames), the camera at the town in its mode, the gate fully open. The camera mode a leave brings
    // back stays as the entry kept it.
    bool ReturnPlayer() { return EngineProtocol::GetApi().ReturnPlayerToTown(this) != 0; }
    // Only the camera of ReturnPlayer, without the window.
    bool PutCameraHere() { return EngineProtocol::GetApi().PutCameraAtTown(this) != 0; }
    // The vehicle at the end of the entry (entering) or exit path, standing, turned along it: where
    // the town's drive along it ends.
    bool PlaceVehicleAtPathEnd(EngineVehicle& vehicle, bool entering)
    {
        return EngineProtocol::GetApi().PlaceVehicleAtTownPathEnd(this, &vehicle, entering ? 1 : 0) != 0;
    }
    // The town window's leave as its button does (quick: no exit cinematic), without TownLeaveAskedEvent.
    static bool LeaveFromWindow(bool quick) { return EngineProtocol::GetApi().LeaveTownFromWindow(quick ? 1 : 0) != 0; }

    // The wares the town's shop trades (in prototype id order), with the prices its shop window
    // shows now (the prices are rolled for each game and follow the stock); empty when the town
    // has no shop.
    std::vector<EngineProtocolArticle> GetArticles() const;
    // Writes the ware article.prototypeId: its amount, price factors and whether its stock
    // regenerates. False when the shop does not trade it (or there is no shop).
    bool SetArticle(const EngineProtocolArticle& article)
    {
        return EngineProtocol::GetApi().SetTownArticle(this, &article) != 0;
    }
    // The price of one of that ware in the town's shop with stock of it in stock (nothing: the
    // stock it has): playerBuys - what the player pays, else what the player gets for one (no
    // item's condition). -1: no shop, or (buying) it does not trade the ware; selling one it has
    // no article of makes it, as a sale does.
    std::int32_t GetWarePrice(std::int32_t prototypeId, bool playerBuys, std::int32_t stock = -1)
    {
        return EngineProtocol::GetApi().GetTownWarePrice(this, prototypeId, stock, playerBuys ? 1 : 0);
    }
    // What the town's workshop asks for amount of a service to the vehicle, by its own prices
    // (WorkshopServiceEvent): Repair - health of the part in slotName (empty or "CHASSIS": the
    // vehicle's own health), Refuel - fuel, Recharge - shells of gun. -1: no workshop, no such
    // part, or no gun.
    std::int32_t GetServicePrice(EngineVehicle& vehicle, EngineProtocolWorkshopService service, float amount,
                                 const std::string& slotName = {}, EngineGun* gun = nullptr)
    {
        return EngineProtocol::GetApi().GetWorkshopServicePrice(this, &vehicle, service,
                                                                slotName.empty() ? nullptr : slotName.c_str(), gun,
                                                                amount);
    }
    // The town's workshop repairs the player's truck with the player's money, as its service page
    // does: partObjectId -1 - Repair all (the hull first, then each part, cut to the money); else the
    // repair list's item of that object (the truck's own id: its hull) at units, nothing when their
    // price is more than the money. For another truck make it the player's first
    // (EngineGame::SetPlayerVehicleStandIn) with its owner's money: what the game took is the money
    // gone. False: it could not run.
    bool RepairPlayerTruck(std::int32_t partObjectId, std::int32_t units)
    {
        return EngineProtocol::GetApi().RepairPlayerTruckInWorkshop(this, partObjectId, units) != 0;
    }
    // The town's workshop serves the player's truck with the player's money, as its service page
    // does (Repair, Refuel or Recharge): targetObjectId -1 - the page's "all" button (each cut to
    // the money); else that list's item of the object (Repair: the truck's own id - its hull - or a
    // part's; Refuel: the truck's; Recharge: a gun's) at units, nothing when their price is more
    // than the money. For another truck make it the player's first (EngineGame::
    // SetPlayerVehicleStandIn) with its owner's money: what the game took is the money gone. False:
    // it could not run.
    bool ServePlayerTruck(EngineProtocolWorkshopService service, std::int32_t targetObjectId, std::int32_t units)
    {
        return EngineProtocol::GetApi().ServePlayerTruckInWorkshop(this, service, targetObjectId, units) != 0;
    }
    // What the town's shop asks (playerBuys) or gives for an item of that prototype in that
    // condition (0 .. 1), by its own prices (a ware's article, else the item's own price); -1: no
    // shop or prototype.
    std::int32_t GetItemPrice(int prototypeId, bool playerBuys, float condition = 1.0f)
    {
        return EngineProtocol::GetApi().GetWorkshopItemPrice(this, prototypeId, playerBuys ? 1 : 0, condition);
    }
    // ... for an item object that is there (in a truck's trunk or slot, in the town's storage), as
    // the town's trade window prices it: the object's own price (its affixes and condition too).
    // Below 0: not priced (no such object, no shop of the town takes it).
    std::int32_t GetObjectPrice(const EngineObject& item, bool playerBuys)
    {
        return EngineProtocol::GetApi().GetTownObjectPrice(this, item.GetId(), playerBuys ? 1 : 0);
    }

    // What its workshops sell besides the wares, by kind: the shop's Goods and GunsAndGadgets, the
    // vehicle shop's CabinsAndBaskets and Vehicles (the trucks for sale lie there). The level's
    // file fills them (unless EngineGame::SetTownStoragesFilledByGame(false)), the town makes guns
    // for GunsAndGadgets once; trade changes them (ObjectRepositoryChangedEvent).
    enum class StorageKind : std::int32_t
    {
        ByPrototype = -1,  // PutIntoStorage: where the workshop sorts the object's prototype
        Goods = EngineProtocolStorageKind_Goods,
        CabinsAndBaskets = EngineProtocolStorageKind_CabinsAndBaskets,
        Vehicles = EngineProtocolStorageKind_Vehicles,
        GunsAndGadgets = EngineProtocolStorageKind_GunsAndGadgets,
    };
    static constexpr int StorageKindCount = EngineProtocolStorageKind_Count;
    // The storage of that kind (its items: EngineRepository::GetItems); null when none of its
    // workshops has one.
    EngineRepository* GetStorage(StorageKind kind) const
    {
        return static_cast<EngineRepository*>(EngineProtocol::GetApi().GetTownStorage(
            const_cast<EngineTown*>(this), static_cast<EngineProtocolStorageKind>(kind)));
    }
    // Puts the object (one in no repository, e.g. just made) into the storage of that kind at
    // that place of its grid (-1: the first free one, also when that one is taken), as the
    // level's file does. False: no such storage or object, or no room (logged).
    bool PutIntoStorage(const EngineObject& object, StorageKind kind = StorageKind::ByPrototype, int column = -1,
                        int row = -1)
    {
        return EngineProtocol::GetApi().PutIntoTownStorage(this, object.GetId(),
                                                           static_cast<EngineProtocolStorageKind>(kind), column,
                                                           row) != 0;
    }
    // The object is the town's own offer: what the level's file put into its storages, as the game lists it and
    // the saves keep it (a part or truck a player sold is none; the game takes those out when it loads the level
    // again).
    bool IsOwnOffer(std::int32_t objectId) const
    {
        return EngineProtocol::GetApi().IsTownOriginalObject(const_cast<EngineTown*>(this), objectId) != 0;
    }
    // ... the replacement listed as the town's own in the object's place. False: the object is not listed.
    bool ReplaceOwnOffer(std::int32_t objectId, std::int32_t replacementId)
    {
        return EngineProtocol::GetApi().ReplaceTownOriginalObject(this, objectId, replacementId) != 0;
    }

    // The workshop exchange window's deal for a cabin or basket on any vehicle, by the game's own
    // exchange: part (a Cabin or Basket in this town's storage, on no vehicle) goes onto vehicle;
    // the guns (and a cabin's gadgets) of its old part go to this town with it, the new part's own
    // come along, the vehicle keeps its skin; for a basket the trunk items of soldIds (object ids)
    // go to the town, the rest stays. No money changes. False: not done (logged).
    bool ExchangeVehiclePart(EngineVehicle& vehicle, const EngineObject& part, std::span<const std::int32_t> soldIds = {})
    {
        return EngineProtocol::GetApi().ExchangeVehiclePart(this, &vehicle, part.GetId(), soldIds.data(),
                                                            static_cast<std::int32_t>(soldIds.size())) != 0;
    }
    // ... after the exchange window's drags between the two trucks: each move takes the gun or
    // gadget on vehicle's fromSlot onto the new part's toSlot (the new part's own one there goes to
    // this town), so it stays on vehicle with the new part. False: not done (logged; the moved ones
    // are back).
    bool ExchangeVehiclePart(EngineVehicle& vehicle, const EngineObject& part, std::span<const std::int32_t> soldIds,
                             std::span<const EngineProtocolSlotMove> moves)
    {
        return EngineProtocol::GetApi().ExchangeVehiclePartMoving(
                   this, &vehicle, part.GetId(), soldIds.data(), static_cast<std::int32_t>(soldIds.size()),
                   moves.data(), static_cast<std::int32_t>(moves.size())) != 0;
    }
    // ... with a try-on truck of EngineVehicle::MakeTradeVehicle as it is then: what it carries on
    // its part (the part's own guns and gadgets, and those moved onto it from vehicle) comes along
    // with the part onto vehicle; the try-on truck is deleted. False: not done (logged; the try-on
    // truck stays).
    bool ExchangeVehiclePartWith(EngineVehicle& vehicle, const EngineVehicle& tradeVehicle,
                                 std::span<const std::int32_t> soldIds = {})
    {
        return EngineProtocol::GetApi().ExchangeVehiclePartWith(this, &vehicle, tradeVehicle.GetId(), soldIds.data(),
                                                                static_cast<std::int32_t>(soldIds.size())) != 0;
    }

    // The workshop exchange window's deal for the whole truck, by the game's own steps, on a
    // vehicle any object holds (a team): truck (this town's truck for sale) takes vehicle's place
    // in what holds it (position, rotation, side, god mode); the trunk items of soldIds (object
    // ids) go to the town first, then vehicle goes to the town's storage with what it carries. No
    // money changes. False: not done (logged).
    bool ExchangeVehicle(EngineVehicle& vehicle, const EngineVehicle& truck, std::span<const std::int32_t> soldIds = {})
    {
        return EngineProtocol::GetApi().ExchangeVehicle(this, &vehicle, truck.GetId(), soldIds.data(),
                                                        static_cast<std::int32_t>(soldIds.size())) != 0;
    }

    // A gun or gadget of this town's shop dragged onto vehicle's empty slot, as the item windows
    // do it: part (in this town's storage) goes onto the slot itself, with its affixes and
    // condition. Not a cabin's or basket's slot (ExchangeVehiclePart). No money changes. False: not
    // done (logged; the part stays in the storage).
    bool BuyVehicleSlotPart(EngineVehicle& vehicle, const std::string& slotName, const EngineObject& part)
    {
        return EngineProtocol::GetApi().BuyVehicleSlotPart(this, &vehicle, slotName.c_str(), part.GetId()) != 0;
    }

    // The gun or gadget on vehicle's slot dragged into this town's shop, as the item windows do it:
    // into the town's storage of its kind, repaired and a gun loaded full as the shop keeps what it
    // buys. No money changes. Its object id; nothing when not done (logged; it stays on the slot).
    std::optional<std::int32_t> SellVehicleSlotPart(EngineVehicle& vehicle, const std::string& slotName)
    {
        const std::int32_t id = EngineProtocol::GetApi().SellVehicleSlotPart(this, &vehicle, slotName.c_str());
        return id >= 0 ? std::optional<std::int32_t>(id) : std::nullopt;
    }
    // An item (e.g. of a truck's trunk) sold to the town as its shop takes one: out of its
    // repository, a ware into the shop's stock (deleted), anything else into the town's storage
    // (repaired, a gun loaded full). No money changes. False: it cannot (then it stays).
    bool SellItem(const EngineObject& item)
    {
        return EngineProtocol::GetApi().SellTownItem(this, item.GetId()) != 0;
    }
    // Wares bought from the shop's list: its stock goes down by count (the wares are the caller's
    // to make). False: the stock is lower, or no shop sells it here.
    bool SellWares(int prototypeId, int count)
    {
        return EngineProtocol::GetApi().SellTownWares(this, prototypeId, count) != 0;
    }

private:
    // The game's own view of the town.
    const hta::Town& Game() const { return *hta::Town::At(GetAddress()); }
};
