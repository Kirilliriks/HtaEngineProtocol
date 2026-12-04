// LuaGameObject.h
//
// A game object (vehicle, building, ...) as the game's Lua sees it: wraps the object value
// and calls its methods by name, exactly as the game's scripts do. All methods return false
// when the call failed; the reason is in LuaScript::GetLastError().

#pragma once

#include "lua/LuaValue.h"
#include "math/MathTypes.h"

#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

class LuaGameObject
{
public:
    LuaGameObject() = default;
    explicit LuaGameObject(LuaValue object) : object(std::move(object)) {}

    // Holds an object (not nil). It may still have been removed by the game.
    bool IsValid() const { return object.IsReference(); }
    const LuaValue& GetLuaValue() const { return object; }

    bool GetPosition(Vector3& position) const;
    bool SetPosition(const Vector3& position) const;
    // object:SetGamePositionOnGround(position): there, on the ground below or above it (how the
    // game's scripts place a vehicle they create, data\scripts\server.lua CreateVehicle).
    bool SetPositionOnGround(const Vector3& position) const;
    bool GetRotation(Quaternion& rotation) const;
    bool SetRotation(const Quaternion& rotation) const;
    bool GetDirection(Vector3& direction) const;
    bool GetLinearVelocity(Vector3& velocity) const;
    bool SetLinearVelocity(const Vector3& velocity) const;
    bool GetAngularVelocity(Vector3& velocity) const;
    bool SetAngularVelocity(const Vector3& velocity) const;

    // object:GetId(): the engine's object id (GetEntityByID, EngineMemoryHook::FindObject).
    bool GetId(int& objectId) const;

    // object:GetProperty("Prototype").AsString, e.g. "Ural01".
    bool GetPrototypeName(std::string& prototypeName) const;

    // object:GetName(): its object name (what GetEntityByName finds).
    bool GetName(std::string& objectName) const;

    // object:GetBelong(): its side (relationship.xml), e.g. 1100 the player's, 1001 bandits.
    bool GetBelong(int& belong) const;

    // object:AddModifier(property, modification), e.g. ("hp", "= 120"): the modification is an
    // operator (= + - * / ^) and a value.
    bool AddModifier(std::string_view propertyName, std::string_view modification) const;

    // Puts it on that side (the "Belong" modifier), as GetBelong reads it.
    bool SetBelong(int belong) const;

    // Health through the "hp" modifier (there is no SetHealth): set to a value, or reduced. Read
    // it with EngineVehicle::GetHealth: the game's vehicle:GetHealth() crashes the game on a
    // vehicle without a chassis.
    bool SetHealth(float health) const;
    bool ReduceHealth(float damage) const;

    // object:GetSkin() / SetSkin(n): the texture variant.
    bool GetSkin(int& skin) const;
    bool SetSkin(int skin) const;

    // DummyObject (a building the level's scripts create, data\scripts\server.lua
    // CreateNewDummyObject): object:SetModelName(model), e.g. "house1".
    bool SetModelName(std::string_view modelName) const;
    // SgNodeObj (an effect, CreateNewSgNodeObject): object:SetSgNode(node), e.g.
    // "ET_PS_HOUSE_MED_FIRE", and object:SetScale(scale).
    bool SetSgNode(std::string_view nodeName) const;
    bool SetScale(float scale) const;

    // object:setImmortalMode(on)
    bool SetImmortalMode(bool immortal) const;

    // object:Remove()
    bool Remove() const;

    // object:GetParent(): e.g. a vehicle's team. parent is not valid when it has none.
    bool GetParent(LuaGameObject& parent) const;

    // object:AddChild(child): e.g. team:AddChild(vehicle), as data\scripts\server.lua does.
    bool AddChild(const LuaGameObject& child) const;

protected:
    bool CallVectorGetter(std::string_view methodName, Vector3& vector) const;
    bool CallVectorSetter(std::string_view methodName, const Vector3& vector) const;
    bool CallNumberGetter(std::string_view methodName, float& number) const;
    bool CallNumberSetter(std::string_view methodName, float number) const;
    bool CallMethod(std::string_view methodName, std::initializer_list<LuaValue> arguments = {}) const;

    LuaValue object;
};
