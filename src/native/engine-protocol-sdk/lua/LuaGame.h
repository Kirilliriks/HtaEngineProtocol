// LuaGame.h
//
// The game's global Lua functions the mod uses (from data\scripts or engine built-ins),
// called by name exactly as the game's scripts do; nothing in data\scripts is changed.

#pragma once

#include "lua/LuaGameObject.h"
#include "lua/LuaVehicle.h"
#include "math/MathTypes.h"

#include <string>
#include <string_view>

class LuaGame
{
public:
    LuaGame() = delete;

    // data\scripts\dialoghelpers.lua: GetPlayerVehicle() -> g_Player:GetVehicle()
    static LuaVehicle GetPlayerVehicle();

    // The player gets a new truck of this prototype, as data\scripts\debug.lua
    // AddPlayerNewVehicle does it: the new one is created (belong 1100, the player's), the old
    // one (if any) goes into a team of its own that is removed with it, and the new one is given
    // to g_Player (g_Player:AddChild). Its place is the caller's. Not valid when it could not be
    // created (the player keeps the old one then).
    static LuaVehicle ReplacePlayerVehicle(std::string_view prototypeName);
    // The same with a vehicle that exists already (e.g. made from a saved game's text,
    // EngineObject::LoadXml): the old one goes, this one is given to g_Player. Not valid when it
    // could not be given.
    static LuaVehicle GivePlayerVehicle(const LuaGameObject& vehicle);

    // A vehicle in its own team, like data\scripts\server.lua CreateVehicle does: every vehicle of
    // the game belongs to a team, and the game's AI and scripts fail an assertion ("param is ID
    // but an object type is expected") on one without (e.g. an enemy near a town). The team is
    // named <objectName>_OwnTeam (LuaVehicle::RemoveWithOwnTeam removes it with the vehicle).
    // Engine built-ins CreateNewObject{prototypeName, objName, belong}, GetEntityByID(id),
    // team:AddChild(vehicle). Not valid (IsValid() false) when the game could not create it.
    static LuaVehicle CreateVehicle(std::string_view prototypeName, std::string_view objectName, int belong);

    static constexpr std::string_view OwnTeamSuffix = "_OwnTeam";

    // data\scripts\server.lua CreateTeam(name, belong, position, {prototypeName}): a team of one
    // vehicle, created exactly the way the game's scripts create enemies. The vehicle is named
    // GetTeamVehicleName(teamName). Returns the team; not valid when it could not be created.
    static LuaGameObject CreateTeamOfOne(std::string_view teamName, int belong, const Vector3& position,
                                         std::string_view prototypeName);
    // The name server.lua's CreateTeam gives the first vehicle of the team it creates.
    static std::string GetTeamVehicleName(std::string_view teamName) { return std::string(teamName) + "_vehicle_0"; }
    // A team named teamName holding this vehicle, which exists already (e.g. made from a saved
    // game's text, EngineObject::LoadXml), as CreateVehicle puts a new one into its own team.
    // Returns the team; not valid when it could not be made (the vehicle stays as it was).
    static LuaGameObject CreateTeamFor(const LuaGameObject& vehicle, std::string_view teamName, int belong);

    // Engine built-in CreateNewObject{prototypeName, objName, belong} + GetEntityByID: any object
    // (a team, or a vehicle that is put into a team right after). Not valid when not created.
    static LuaGameObject CreateObject(std::string_view prototypeName, std::string_view objectName, int belong);

    // data\scripts\server.lua: GetEntityByID(id) / GetEntityByName(name). Not valid when there
    // is no such object.
    static LuaVehicle GetVehicleById(int objectId);
    static LuaVehicle GetVehicleByName(std::string_view objectName);
    static LuaGameObject GetObjectByName(std::string_view objectName);
    static LuaGameObject GetObjectById(int objectId);

    // g_Player:GetMoney() / g_Player:AddMoney(amount) (Player's Lua methods, data in the engine
    // data file [player]): the player's money; a negative amount takes money (not below 0), a
    // positive one is given as the game gives it (its sound and message). SetPlayerMoney gives or
    // takes the difference.
    static bool GetPlayerMoney(int& money);
    static bool AddPlayerMoney(int amount);
    static bool SetPlayerMoney(int money);

    // Engine built-in ChangeMode("GS_GAME") (the engine data's [game] change-mode): the game
    // turns its interface on for play (the Esc menu, inventory, map and the other keys of the
    // interface), as at the end of a cinematic.
    static bool ChangeModeToGame();

    // The story as the game's scripts write it (the engine data's [story]):
    // data\scripts\server.lua SetVar(name, value): a story variable, kept on the trigger
    // StoryVariablesTrigger (GetVar reads it back);
    static constexpr const char* StoryVariablesTrigger = "GlobalVar";
    static bool SetStoryVariable(std::string_view name, const LuaValue& value);
    // dialoghelpers.lua AddHistory(text) / AddBook(text, bookText): a journal entry (a book is
    // added once);
    static bool AddJournalHistory(std::string_view text);
    static bool AddJournalBook(std::string_view text, std::string_view bookText);
    // the map's knowledge, LevelInfoManager:AddKnownLevel(level), AddVisibilityCircleForLevel(
    // level, centre, radius) and AddVisibilityRectForLevel(level, values): a level the map knows,
    // an opened circle or rectangle of it.
    static bool AddKnownLevel(std::string_view level);
    static bool AddMapCircle(std::string_view level, const Vector3& centre, float radius);
    static bool AddMapRectangle(std::string_view level, float value0, float value1, float value2, float value3);

    // Engine built-in GetCameraPos(): where the game camera is.
    static bool GetCameraPosition(Vector3& position);

    // Engine built-in LOG(text): writes a line to exmachina.log.
    static bool WriteToGameLog(std::string_view text);

    // Engine built-ins AddFadingMsgFormatted(text) / AddImportantFadingMsgFormatted(text): a line
    // in the game's fading messages (the list on the left, like "Game saved"; the important one in
    // the middle, like the quests'), as the game shows it. @AARRGGBB in the text colours what
    // follows (e.g. "@fffed11bName@ffffffff: hello"); the text is the format of the game's
    // %1s-style formatting (no parameters given), so it must not hold a '%'. Text in the game's
    // ANSI code page.
    static bool AddFadingMessage(std::string_view text);
    static bool AddImportantFadingMessage(std::string_view text);
};
