// LuaGameObject.cpp

#include "lua/LuaGameObject.h"

#include "lua/LuaScript.h"
#include "lua/LuaMath.h"

#include <format>

bool LuaGameObject::CallMethod(std::string_view methodName, std::initializer_list<LuaValue> arguments) const
{
    LuaScript::CallMethod(object, methodName, arguments);
    return LuaScript::LastCallSucceeded();
}

bool LuaGameObject::CallVectorGetter(std::string_view methodName, Vector3& vector) const
{
    const LuaValue result = LuaScript::CallMethod(object, methodName);
    return LuaScript::LastCallSucceeded() && LuaMath::ReadVector(result, vector);
}

bool LuaGameObject::CallVectorSetter(std::string_view methodName, const Vector3& vector) const
{
    const LuaValue engineVector = LuaMath::CreateVector(vector);
    return LuaScript::LastCallSucceeded() && CallMethod(methodName, {engineVector});
}

bool LuaGameObject::CallNumberGetter(std::string_view methodName, float& number) const
{
    const LuaValue result = LuaScript::CallMethod(object, methodName);
    if (!LuaScript::LastCallSucceeded() || !result.IsNumber())
    {
        return false;
    }
    number = static_cast<float>(result.AsNumber());
    return true;
}

bool LuaGameObject::CallNumberSetter(std::string_view methodName, float number) const
{
    return CallMethod(methodName, {number});
}

bool LuaGameObject::GetPosition(Vector3& position) const
{
    return CallVectorGetter("GetPosition", position);
}

bool LuaGameObject::SetPosition(const Vector3& position) const
{
    return CallVectorSetter("SetPosition", position);
}

bool LuaGameObject::SetPositionOnGround(const Vector3& position) const
{
    return CallVectorSetter("SetGamePositionOnGround", position);
}

bool LuaGameObject::GetRotation(Quaternion& rotation) const
{
    const LuaValue result = LuaScript::CallMethod(object, "GetRotation");
    return LuaScript::LastCallSucceeded() && LuaMath::ReadQuaternion(result, rotation);
}

bool LuaGameObject::SetRotation(const Quaternion& rotation) const
{
    const LuaValue engineQuaternion = LuaMath::CreateQuaternion(rotation);
    return LuaScript::LastCallSucceeded() && CallMethod("SetRotation", {engineQuaternion});
}

bool LuaGameObject::GetDirection(Vector3& direction) const
{
    return CallVectorGetter("GetDirection", direction);
}

bool LuaGameObject::GetLinearVelocity(Vector3& velocity) const
{
    return CallVectorGetter("GetLinearVelocity", velocity);
}

bool LuaGameObject::SetLinearVelocity(const Vector3& velocity) const
{
    return CallVectorSetter("SetLinearVelocity", velocity);
}

bool LuaGameObject::GetAngularVelocity(Vector3& velocity) const
{
    return CallVectorGetter("GetAngularVelocity", velocity);
}

bool LuaGameObject::SetAngularVelocity(const Vector3& velocity) const
{
    return CallVectorSetter("SetAngularVelocity", velocity);
}

bool LuaGameObject::GetId(int& objectId) const
{
    float number = 0.0f;
    if (!CallNumberGetter("GetId", number))
    {
        return false;
    }
    objectId = static_cast<int>(number);
    return true;
}

bool LuaGameObject::GetPrototypeName(std::string& prototypeName) const
{
    const LuaValue property = LuaScript::CallMethod(object, "GetProperty", {"Prototype"});
    if (!LuaScript::LastCallSucceeded() || !property.IsReference())
    {
        return false;
    }
    const LuaValue text = LuaScript::GetField(property, "AsString");
    if (!text.IsString() || text.AsString().empty())
    {
        return false;
    }
    prototypeName = text.AsString();
    return true;
}

bool LuaGameObject::GetName(std::string& objectName) const
{
    const LuaValue result = LuaScript::CallMethod(object, "GetName");
    if (!LuaScript::LastCallSucceeded() || !result.IsString())
    {
        return false;
    }
    objectName = result.AsString();
    return true;
}

bool LuaGameObject::GetBelong(int& belong) const
{
    float number = 0.0f;
    if (!CallNumberGetter("GetBelong", number))
    {
        return false;
    }
    belong = static_cast<int>(number);
    return true;
}

bool LuaGameObject::AddModifier(std::string_view propertyName, std::string_view modification) const
{
    return CallMethod("AddModifier", {propertyName, modification});
}

bool LuaGameObject::SetBelong(int belong) const
{
    return AddModifier("Belong", std::format("= {}", belong));
}

bool LuaGameObject::SetHealth(float health) const
{
    return AddModifier("hp", std::format("= {:.3f}", health));
}

bool LuaGameObject::ReduceHealth(float damage) const
{
    return AddModifier("hp", std::format("- {:.3f}", damage));
}

bool LuaGameObject::GetSkin(int& skin) const
{
    float number = 0.0f;
    if (!CallNumberGetter("GetSkin", number))
    {
        return false;
    }
    skin = static_cast<int>(number);
    return true;
}

bool LuaGameObject::SetSkin(int skin) const
{
    return CallMethod("SetSkin", {skin});
}

bool LuaGameObject::SetModelName(std::string_view modelName) const
{
    return CallMethod("SetModelName", {modelName});
}

bool LuaGameObject::SetSgNode(std::string_view nodeName) const
{
    return CallMethod("SetSgNode", {nodeName});
}

bool LuaGameObject::SetScale(float scale) const
{
    return CallNumberSetter("SetScale", scale);
}

bool LuaGameObject::SetImmortalMode(bool immortal) const
{
    return CallMethod("setImmortalMode", {immortal});
}

bool LuaGameObject::Remove() const
{
    return CallMethod("Remove");
}

bool LuaGameObject::GetParent(LuaGameObject& parent) const
{
    const LuaValue result = LuaScript::CallMethod(object, "GetParent");
    if (!LuaScript::LastCallSucceeded())
    {
        return false;
    }
    parent = result.IsReference() ? LuaGameObject(result) : LuaGameObject();
    return true;
}

bool LuaGameObject::AddChild(const LuaGameObject& child) const
{
    return CallMethod("AddChild", {child.GetLuaValue()});
}
