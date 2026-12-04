// LuaGame.cpp

#include "lua/LuaGame.h"

#include "lua/LuaScript.h"
#include "lua/LuaMath.h"
#include "objects/EngineGame.h"

#include <string>

LuaVehicle LuaGame::GetPlayerVehicle()
{
    return LuaVehicle(LuaScript::CallFunction("GetPlayerVehicle"));
}

namespace
{
    constexpr std::string_view TeamPrototypeName = "team";
}

LuaVehicle LuaGame::ReplacePlayerVehicle(std::string_view prototypeName)
{
    if (!LuaGameObject(LuaScript::GetGlobal("g_Player")).IsValid())
    {
        return LuaVehicle();
    }
    // the new one first: when it cannot be made, the player keeps the old one
    const LuaGameObject vehicle = CreateObject(prototypeName, "", EngineGame::PlayerBelong);
    return vehicle.IsValid() ? GivePlayerVehicle(vehicle) : LuaVehicle();
}

LuaVehicle LuaGame::GivePlayerVehicle(const LuaGameObject& vehicle)
{
    const LuaGameObject player(LuaScript::GetGlobal("g_Player"));
    if (!player.IsValid() || !vehicle.IsValid())
    {
        return LuaVehicle();
    }
    if (const LuaVehicle oldVehicle = GetPlayerVehicle(); oldVehicle.IsValid())
    {
        const LuaGameObject team = CreateObject(TeamPrototypeName, "TempTeam", EngineGame::PlayerBelong);
        if (team.IsValid())
        {
            team.AddChild(oldVehicle);
            team.Remove();
        }
    }
    if (!player.AddChild(vehicle))
    {
        return LuaVehicle();
    }
    return LuaVehicle(vehicle.GetLuaValue());
}

LuaGameObject LuaGame::CreateObject(std::string_view prototypeName, std::string_view objectName, int belong)
{
    const LuaValue arguments = LuaScript::CreateTable();
    LuaScript::SetTableField(arguments, "prototypeName", prototypeName);
    LuaScript::SetTableField(arguments, "objName", objectName);
    LuaScript::SetTableField(arguments, "belong", belong);
    const LuaValue objectId = LuaScript::CallFunction("CreateNewObject", {arguments});
    if (!LuaScript::LastCallSucceeded() || !objectId.IsNumber())
    {
        return LuaGameObject();
    }
    const LuaValue object = LuaScript::CallFunction("GetEntityByID", {objectId});
    return LuaScript::LastCallSucceeded() && object.IsReference() ? LuaGameObject(object) : LuaGameObject();
}

LuaGameObject LuaGame::CreateTeamFor(const LuaGameObject& vehicle, std::string_view teamName, int belong)
{
    const LuaGameObject team = vehicle.IsValid() ? CreateObject(TeamPrototypeName, teamName, belong) : LuaGameObject();
    if (team.IsValid() && !team.AddChild(vehicle))
    {
        team.Remove();
        return LuaGameObject();
    }
    return team;
}

LuaVehicle LuaGame::CreateVehicle(std::string_view prototypeName, std::string_view objectName, int belong)
{
    const LuaGameObject vehicle = CreateObject(prototypeName, objectName, belong);
    if (!vehicle.IsValid())
    {
        return LuaVehicle();
    }
    const LuaGameObject team =
        CreateObject(TeamPrototypeName, std::string(objectName) + std::string(OwnTeamSuffix), belong);
    if (team.IsValid())
    {
        team.AddChild(vehicle);
    }
    return LuaVehicle(vehicle.GetLuaValue());
}

LuaVehicle LuaGame::GetVehicleById(int objectId)
{
    const LuaValue object = LuaScript::CallFunction("GetEntityByID", {objectId});
    return LuaScript::LastCallSucceeded() ? LuaVehicle(object) : LuaVehicle();
}

LuaVehicle LuaGame::GetVehicleByName(std::string_view objectName)
{
    const LuaValue object = LuaScript::CallFunction("GetEntityByName", {objectName});
    return LuaScript::LastCallSucceeded() ? LuaVehicle(object) : LuaVehicle();
}

LuaGameObject LuaGame::CreateTeamOfOne(std::string_view teamName, int belong, const Vector3& position,
                                       std::string_view prototypeName)
{
    const LuaValue prototypeNames = LuaScript::CreateTable();
    LuaScript::SetTableElement(prototypeNames, 1, prototypeName);
    const LuaValue enginePosition = LuaMath::CreateVector(position);
    const LuaValue team = LuaScript::CallFunction("CreateTeam", {teamName, belong, enginePosition, prototypeNames});
    return LuaScript::LastCallSucceeded() && team.IsReference() ? LuaGameObject(team) : LuaGameObject();
}

LuaGameObject LuaGame::GetObjectByName(std::string_view objectName)
{
    const LuaValue object = LuaScript::CallFunction("GetEntityByName", {objectName});
    return LuaScript::LastCallSucceeded() && object.IsReference() ? LuaGameObject(object) : LuaGameObject();
}

LuaGameObject LuaGame::GetObjectById(int objectId)
{
    const LuaValue object = LuaScript::CallFunction("GetEntityByID", {objectId});
    return LuaScript::LastCallSucceeded() && object.IsReference() ? LuaGameObject(object) : LuaGameObject();
}

bool LuaGame::GetPlayerMoney(int& money)
{
    const LuaValue player = LuaScript::GetGlobal("g_Player");
    if (!player.IsReference())
    {
        return false;
    }
    const LuaValue result = LuaScript::CallMethod(player, "GetMoney");
    if (!LuaScript::LastCallSucceeded() || !result.IsNumber())
    {
        return false;
    }
    money = static_cast<int>(result.AsNumber());
    return true;
}

bool LuaGame::AddPlayerMoney(int amount)
{
    const LuaValue player = LuaScript::GetGlobal("g_Player");
    if (!player.IsReference())
    {
        return false;
    }
    LuaScript::CallMethod(player, "AddMoney", {amount});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::SetPlayerMoney(int money)
{
    int current = 0;
    if (!GetPlayerMoney(current))
    {
        return false;
    }
    return money == current || AddPlayerMoney(money - current);
}

bool LuaGame::SetStoryVariable(std::string_view name, const LuaValue& value)
{
    LuaScript::CallFunction("SetVar", {LuaValue(name), value});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::AddJournalHistory(std::string_view text)
{
    LuaScript::CallFunction("AddHistory", {LuaValue(text)});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::AddJournalBook(std::string_view text, std::string_view bookText)
{
    LuaScript::CallFunction("AddBook", {LuaValue(text), LuaValue(bookText)});
    return LuaScript::LastCallSucceeded();
}

namespace
{
    constexpr const char* LevelInfoManager = "LevelInfoManager";
}

bool LuaGame::AddKnownLevel(std::string_view level)
{
    LuaScript::CallMethod(LuaScript::GetGlobal(LevelInfoManager), "AddKnownLevel", {LuaValue(level)});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::AddMapCircle(std::string_view level, const Vector3& centre, float radius)
{
    LuaScript::CallMethod(LuaScript::GetGlobal(LevelInfoManager), "AddVisibilityCircleForLevel",
                          {LuaValue(level), LuaMath::CreateVector(centre), LuaValue(radius)});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::AddMapRectangle(std::string_view level, float value0, float value1, float value2, float value3)
{
    LuaScript::CallMethod(LuaScript::GetGlobal(LevelInfoManager), "AddVisibilityRectForLevel",
                          {LuaValue(level), LuaValue(value0), LuaValue(value1), LuaValue(value2), LuaValue(value3)});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::ChangeModeToGame()
{
    LuaScript::CallFunction("ChangeMode", {"GS_GAME"});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::GetCameraPosition(Vector3& position)
{
    const LuaValue result = LuaScript::CallFunction("GetCameraPos");
    return LuaScript::LastCallSucceeded() && LuaMath::ReadVector(result, position);
}

bool LuaGame::WriteToGameLog(std::string_view text)
{
    LuaScript::CallFunction("LOG", {text});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::AddFadingMessage(std::string_view text)
{
    LuaScript::CallFunction("AddFadingMsgFormatted", {text});
    return LuaScript::LastCallSucceeded();
}

bool LuaGame::AddImportantFadingMessage(std::string_view text)
{
    LuaScript::CallFunction("AddImportantFadingMsgFormatted", {text});
    return LuaScript::LastCallSucceeded();
}
