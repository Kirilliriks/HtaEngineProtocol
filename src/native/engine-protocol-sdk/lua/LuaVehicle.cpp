// LuaVehicle.cpp

#include "lua/LuaVehicle.h"

#include "lua/LuaScript.h"
#include "lua/LuaGame.h"

bool LuaVehicle::GetThrottle(float& throttle) const
{
    return CallNumberGetter("GetThrottle", throttle);
}

bool LuaVehicle::SetThrottle(float throttle) const
{
    return CallNumberSetter("SetThrottle", throttle);
}

bool LuaVehicle::GetSteer(float& steer) const
{
    return CallNumberGetter("GetSteer", steer);
}

bool LuaVehicle::SetSteer(float steer) const
{
    return CallNumberSetter("SetSteer", steer);
}

bool LuaVehicle::SetCustomControlEnabled(bool enabled) const
{
    return CallMethod("SetCustomControlEnabled", {enabled});
}

bool LuaVehicle::SetCustomControlWeapons(bool enabled) const
{
    return CallMethod("SetCustomControlWeapons", {enabled ? 1 : 0});
}

bool LuaVehicle::GetPartPrototypeName(std::string_view slotName, std::string& prototypeName) const
{
    prototypeName.clear();
    const LuaValue part = LuaScript::CallMethod(object, "GetPartByName", {slotName});
    if (!LuaScript::LastCallSucceeded())
    {
        return false;
    }
    if (!part.IsReference())
    {
        return true;  // empty slot
    }
    return LuaGameObject(part).GetPrototypeName(prototypeName);
}

bool LuaVehicle::SetNewPart(std::string_view slotName, std::string_view prototypeName) const
{
    return CallMethod("SetNewPart", {slotName, prototypeName});
}

bool LuaVehicle::RemovePart(std::string_view slotName) const
{
    const LuaValue part = LuaScript::CallMethod(object, "TakeOffPart", {slotName});
    if (!LuaScript::LastCallSucceeded())
    {
        return false;
    }
    return !part.IsReference() || LuaGameObject(part).Remove();
}

bool LuaVehicle::RemoveWithOwnTeam() const
{
    const LuaValue parent = LuaScript::CallMethod(object, "GetParent");
    const bool removed = Remove();
    if (parent.IsReference())
    {
        const LuaGameObject team(parent);
        std::string teamName;
        if (team.GetName(teamName) && teamName.ends_with(LuaGame::OwnTeamSuffix))
        {
            team.Remove();
        }
    }
    return removed;
}

bool LuaVehicle::TakeOffAllGuns() const
{
    return CallMethod("TakeOffAllGuns");
}

bool LuaVehicle::SetCustomControlWeaponsTarget(const Vector3& target) const
{
    return CallVectorSetter("SetCustomControlWeaponsTarget", target);
}

bool LuaVehicle::CanPlaceItems(std::string_view prototypeName, int amount, bool& fits) const
{
    const LuaValue result = LuaScript::CallMethod(object, "CanPlaceItemsToRepository", {prototypeName, amount});
    fits = LuaScript::LastCallSucceeded() && result.IsTrue();
    return LuaScript::LastCallSucceeded();
}

bool LuaVehicle::AddItems(std::string_view prototypeName, int amount, bool& placed) const
{
    const LuaValue result = LuaScript::CallMethod(object, "AddItemsToRepository", {prototypeName, amount});
    placed = LuaScript::LastCallSucceeded() && result.IsTrue();
    return LuaScript::LastCallSucceeded();
}

bool LuaVehicle::RemoveItems(std::string_view prototypeName, int amount, bool& removed) const
{
    const LuaValue result = LuaScript::CallMethod(object, "RemoveItemsFromRepository", {prototypeName, amount});
    removed = LuaScript::LastCallSucceeded() && result.IsTrue();
    return LuaScript::LastCallSucceeded();
}
