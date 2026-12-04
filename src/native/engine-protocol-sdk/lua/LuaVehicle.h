// LuaVehicle.h
//
// A vehicle as the game's Lua sees it (driving controls, script control, weapons). For what
// Lua cannot do, get the engine object: EngineMemoryHook::FindVehicle(id from GetId()).

#pragma once

#include "lua/LuaGameObject.h"

#include <string>
#include <string_view>
#include <utility>

class LuaVehicle : public LuaGameObject
{
public:
    LuaVehicle() = default;
    explicit LuaVehicle(LuaValue object) : LuaGameObject(std::move(object)) {}

    // Driving controls, -1 .. 1.
    bool GetThrottle(float& throttle) const;
    bool SetThrottle(float throttle) const;
    bool GetSteer(float& steer) const;
    bool SetSteer(float steer) const;

    // vehicle:SetCustomControlEnabled(on): the vehicle takes its controls from scripts.
    bool SetCustomControlEnabled(bool enabled) const;

    // Weapons under script control, aimed at a point in the world.
    bool SetCustomControlWeapons(bool enabled) const;
    bool SetCustomControlWeaponsTarget(const Vector3& target) const;

    // vehicle:Remove(), and its team when that is the one LuaGame::CreateVehicle made for it.
    bool RemoveWithOwnTeam() const;

    // vehicle:TakeOffAllGuns(): removes every gun from the vehicle.
    bool TakeOffAllGuns() const;

    // Parts by slot name ("CABIN", "BASKET", "CABIN_SMALL_GUN", ...):
    // vehicle:GetPartByName(slot):GetProperty("Prototype") - empty when the slot is empty.
    bool GetPartPrototypeName(std::string_view slotName, std::string& prototypeName) const;
    // vehicle:SetNewPart(slot, prototype): replaces the part (or fills the empty slot).
    bool SetNewPart(std::string_view slotName, std::string_view prototypeName) const;
    // vehicle:TakeOffPart(slot):Remove(): empties the slot.
    bool RemovePart(std::string_view slotName) const;

    // Its cargo (EngineVehicle::GetCargoRepository), by prototype name and amount:
    // vehicle:CanPlaceItemsToRepository(name, amount): they fit; vehicle:AddItemsToRepository(name,
    // amount): what does not fit goes into a new chest on the ground (Vehicle::AddItems, see the
    // engine data) - check first; vehicle:RemoveItemsFromRepository(name, amount). placed / fits /
    // removed: what the game answered (false when the call failed too).
    bool CanPlaceItems(std::string_view prototypeName, int amount, bool& fits) const;
    bool AddItems(std::string_view prototypeName, int amount, bool& placed) const;
    bool RemoveItems(std::string_view prototypeName, int amount, bool& removed) const;
};
