// EngineGame.h
//
// The game as a whole (its application object): the level being played, the cinematics, the
// game time, the weather, the game's pause and the player profile.
//
//     if (!EngineGame::IsCinematicPlaying()) ...      // the camera is the player's
//     EngineGame::LoadLevel("r1m1");                  // a fresh level, as the console's /map
//     EngineGame::SetGameTime(EngineGame::GetGameTime() + 3600000);   // an hour later
//
// Game thread only, like every engine object.

#pragma once

#include "EngineProtocolApi.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <initializer_list>
#include <optional>
#include <vector>

class EngineGame
{
public:
    EngineGame() = delete;

    // A cinematic's camera path plays (Lua GetCinematic():InPlay()): a scene of the story, the
    // player does not drive.
    static bool IsCinematicPlaying();

    // Skips the playing cinematic as the player's skip key (Esc) does: it ends at once, its end
    // triggers run (GE_SKIP_CINEMATIC; CinematicEvent Skipped). CinematicEvent's SkipAsked is not
    // raised for it. A town's entry / exit drive only with townCinematicToo (a story's shared skip
    // leaves the player's own drive). False when no cinematic plays, a town's was left (or this
    // game build cannot).
    static bool SkipCinematic(bool townCinematicToo = false);
    // False: the line skip key does nothing in a cinematic. True (as the game starts): it ends the shown
    // line, and the camera waits for lines, so it shortens the cinematic in this game. False returned when
    // the engine cannot be patched (logged).
    static bool SetCinematicLineSkip(bool enabled);
    // True: a story's cinematic does not end by itself: its last camera item waits at its path's end
    // (CinematicEvent EndHeld), until SkipCinematic or until this is cleared.
    static void SetCinematicEndHeld(bool held);
    // A cinematic line's record (CinemaPanel:AddMessage's id): its time, seconds, and its voice's file (a game path,
    // empty: none). Nothing: no such line.
    struct CinematicLine
    {
        float time = 0.0f;
        std::string voice;
    };
    static std::optional<CinematicLine> GetCinematicLine(std::int32_t lineId);

    // True: a trigger's script may pause at a message box while the game goes on (MessageBoxEvent pausable, its
    // result EngineProtocolMessageBoxResult_Pause; TriggerScriptFinishedEvent's pausedScript), resumed with
    // ResumeScript; false: scripts run as the game runs them, the paused ones dropped. False returned when it cannot.
    static bool SetScriptPausing(bool enabled);
    // The paused script goes on from its box, whose call returns answer. False: no such script (or its trigger is
    // gone), or called inside a script.
    static bool ResumeScript(std::int32_t script, std::int32_t answer);
    // The paused script is forgotten, the rest of it not run.
    static bool DropScript(std::int32_t script);

    // Loads data\maps\<levelName> at the start of the next frame: a fresh level (its own start,
    // nothing of a saved game), the one before unloaded; LevelLoadedEvent follows. False when it
    // cannot (logged by EngineProtocol). The level's name as LevelLoadedEvent gives it.
    static bool LoadLevel(const std::string& levelName);

    // The level is the main menu's scene (data\maps\mainmenu; the engine data's [level]): the
    // level's name as LevelLoadedEvent gives it, in any case.
    static bool IsMainMenuLevel(std::string_view levelName);

    // Leaves the level for the main menu, as the in-game menu's "Quit to Main Menu" does once the
    // player said yes (nothing is asked); the game does it in its next frames. False when it
    // cannot (logged by EngineProtocol).
    static bool QuitToMainMenu();
    // Ends the game as the main menu's Quit does once answered yes (asks nothing); within the next
    // frames.
    static bool QuitGame();
    // Saves the game as the save window does (no SaveGameRequestEvent): into the current profile's
    // saves\<saveName>, with description in the save list; quick: as the quick save.
    static bool SaveGame(const std::string& description, const std::string& saveName, bool quick);
    // Saves the game as the game's own autosave does: into the folder the game names for a new autosave, with
    // description in the save list (no SaveGameRequestEvent).
    static bool AutoSaveGame(const std::string& description);
    // Saves the game as the save window does into its empty slot: a new save of the current profile, with description
    // in the save list (no SaveGameRequestEvent).
    static bool SaveNewGame(const std::string& description);
    // Deletes the current profile's saved game of that folder name as the load window's Delete does.
    static bool DeleteSavedGame(const std::string& saveName);
    // A saved game of the current profile: its folder name (as LoadSavedGame takes it), the description the save list
    // shows (the game's text, windows-1251), and when its information file was last written (each save writes it).
    struct SavedGame
    {
        std::string saveName;
        std::string description;
        std::filesystem::file_time_type written;
    };
    // The current profile's saved games, read from their folders (data\profiles\<profile>\saves\<save>\SaveInfo.xml),
    // in no order; a folder without a readable information file is none.
    static std::vector<SavedGame> GetSavedGames();
    // Opens the game's load window as the menus' Load Game does.
    static bool ShowLoadWindow();
    // Holds the level (the game's own pause, kept on: nothing in it moves, no trigger's timer
    // counts, game time stands; LevelTick goes on with no time), or lets it run again.
    static bool SetLevelHeld(bool held);

    // false: the game does not stop its world behind the Esc menu, the inventory / journal /
    // town panel, talks with NPCs, script message boxes and F8 (a pause that is on ends now);
    // true: it pauses as it always did. False when it cannot (logged by EngineProtocol).
    static bool SetPauseAllowed(bool allowed);

    // The game goes on while its window is not active (its update and message pump every frame), or stops again as
    // the game does. What ApplyTestPatch made run for good stays. False when it cannot (logged by EngineProtocol).
    static bool SetRunWhileInactive(bool run);

    // Writes the engine data's [test-patches] entry name over the game's code (test aids, e.g.
    // "pump-never-wait"; the executable on disk stays the original). False when it cannot
    // (logged by EngineProtocol).
    static bool ApplyTestPatch(const char* name);

    // Lets another game start on this PC: closes the game's single-instance mutex (a second
    // game exits at once while it exists). False when this game build has none.
    static bool ReleaseSingleInstanceMutex();
    // Lets another game start from this game's folder in the community builds, whose library.dll
    // holds its log (memory.log) there without sharing: this game's log goes on in
    // memory_client.log (EngineProtocol's UnavoidableCommunityPatchInjection). True when another
    // game can open the log now (also in a build without it).
    static bool ReleaseCommunityPatchMemoryLog();

    // The player's own nav point of that level (the level map's nav point button; one per level)
    // at position (x, y, z), or removed (null), as the map sets it; UserNavPointEvent tells it with
    // byApi 1. False when not added or none to remove (logged by EngineProtocol).
    static bool SetUserNavPoint(const std::string& levelName, const float* position);
    // A square of the level's grid on the level map (its fog of war) shown as the game shows the one
    // the player drives to; MapCellOpenedEvent does not tell it. False: already shown, no such square,
    // or the level's grid cannot be made yet (its size is known once the level was loaded).
    static bool OpenMapCell(const std::string& levelName, int cell);
    // The index-th level of the level map's grids (0, 1, ...): its name and squares (1 shown, 0
    // hidden). False past the last one.
    static bool GetMapCells(int index, std::string& levelName, std::vector<std::uint8_t>& cells);
    // A town's prices the level map keeps (shown on the map away from the town; the game keeps them as
    // the player leaves the town, TownPricesRecordedEvent): the index-th town with prices, of the levels of
    // the map's grids; false past the last one. Set: kept as these (no event); false when the town has no
    // map info here (logged by EngineProtocol).
    static bool GetTownPrices(int index, std::string& levelName, std::string& townName,
                              std::vector<EngineProtocolTownPrice>& prices);
    static bool SetTownPrices(const std::string& levelName, const std::string& townName,
                              const std::vector<EngineProtocolTownPrice>& prices);
    // The fading lines the player's "take" shows: an item of that prototype taken (its shown name, without an
    // item's affixes), and the trunk full ("... press <the inventory key>"). False when there is no UI.
    static bool ShowItemPickupMessage(int prototypeId);
    static bool ShowItemsLeftMessage();
    // Vehicles a caravan's or vagabonds' team waiting for the player to move out also waits to be far from,
    // as from the player's truck (it removes its vehicles, unseen, only once all are far); empty: the game's
    // own rule. False when it cannot be done (logged by EngineProtocol).
    static bool SetMoveOutWatchers(const std::vector<int>& objectIds);
    // How long the player's cursor must rest on a vehicle for the rocket lock to take it, in seconds
    // (globalproperties.xml LockTimeout); below 0 when this game build does not tell it.
    static float GetRocketLockTimeout();
    // The seconds a dead vehicle stays before the game removes it (not on a frame it is drawn in); below 0 when this
    // game build does not tell it.
    static float GetWreckLifetime();
    // A line of the fading messages' list: the game's text of that string id with its %1d, %2d, ...
    // filled from numbers, as Lua AddFadingMsgByStrIdFormatted adds it (e.g. "fm_player_add_money",
    // {amount}). False when there is no UI yet.
    static bool AddFadingMessageById(const std::string& textId, std::initializer_list<std::int32_t> numbers);

    // Headless (a game nobody watches or plays: a dedicated server): its window hidden and never
    // active, its frames not shown, its input not read, the game running as with an active
    // window; off again: shown, activated, read. False when it cannot (logged by EngineProtocol).
    static bool SetHeadless(bool headless);
    // The game's crash files of this process (exceptions\<exe name><n>.dmp, .log, _game.log) named
    // <exe name><suffix><n>..., numbered on their own, so they never share a number with another process of the game
    // folder (a dedicated server's with the game that started it). False when it cannot (logged by EngineProtocol).
    static bool SetCrashFilesSuffix(const std::string& suffix);
    // The world's cells on the screen, where the game spawns no infection zone's gang and no wanderer, set for these
    // views (none: no cell) in place of the last drawn frame's: for a game whose draw does not show its players'
    // views (a headless one draws none). False without a level's world.
    static bool SetCellsOnScreen(std::span<const EngineProtocolCameraView> views);
    // Every sound of the game (music, speech, effects) at scale (0..1) of the player's options'
    // volumes; while headless kept until it is shown. False when there is no sound system yet.
    static bool SetSoundVolumeScale(float scale);

    // Loads the current profile's saved game of that folder name (e.g. "00000003") as the game's
    // load window does, also from the main menu. False when it could not. At the start of a frame.
    static bool LoadSavedGame(const std::string& saveName);

    // The game time in milliseconds, in months of 31 days (the object container's clock; Lua
    // GetGameTime shows it as hour, minute, day, month, year); -1 when there is none. The
    // level's update advances it; GameTimeChangedEvent tells of the other changes. SetGameTime
    // moves it as if that time had passed and shows that time's light (the part of the day is
    // picked again, Lua UpdateWeather), without a GameTimeChangedEvent.
    static std::int64_t GetGameTime();
    static bool SetGameTime(std::int64_t milliseconds);

    // The weather in use: its index among data\Weather.xml's weathers, as Lua SetWeather takes
    // it (the same in every game with the same data); -1 without a level. SetWeather puts
    // another in use and shows it.
    static int GetWeather();
    static int GetWeatherCount();
    static bool SetWeather(int weather);

    // The part of the day the world shows (0 .. 3, 3 night; -1 without a level). The engine picks
    // it from the game time only when it applies the weather (WeatherAppliedEvent): the level's
    // set-up, leaving a town, a script's SetWeather. SetDayTime keeps it at dayTime on every
    // later apply whatever the clock says (-1: from the clock again) and applies the weather now.
    static int GetDayTime();
    static bool SetDayTime(int dayTime);

    // The player's camera: where it looks, in radians - yaw (-pi..pi) and pitch (within +-0.449
    // while driving). The mouse turns it; the player truck's guns aim along the cursor's ray from
    // it. False without an application. SetCameraAngles turns it there, as the mouse would.
    static bool GetCameraAngles(float& yaw, float& pitch);
    static bool SetCameraAngles(float yaw, float pitch);
    // The camera of the frame being drawn as the game's shaders get it (the renderer's view times
    // its projection, row-major, for row vectors: clip = (x, y, z, 1) * matrix; on screen clip x / w
    // and y / w in -1 .. 1, y up, in front of the camera while w > 0). Read in RenderPresentEvent:
    // the frame shown. False without a renderer.
    static bool GetViewProjection(std::array<float, 16>& matrix);
    // Reads the current profile's saves again into the load window's list (a save another process
    // wrote is listed only after it). False without a saves manager.
    static bool RefreshSaveList();
    // Tests and automation, on the game thread: a key's change given to the game as the player's
    // (keyCode a DIK code; shift: as with a Shift key held), read with the frame's other keys; the
    // mouse's movement added to the next frame's (the cursor moves by deltaX / deltaY pixels) and
    // the buttons (bit n: button n, 0 left) held from the next frame on until the next call. False:
    // no input plugin.
    static bool InjectKey(int keyCode, bool pressed, bool shift = false);
    static bool InjectMouse(int deltaX, int deltaY, int wheel, std::uint32_t buttons);
    // The game's mouse cursor in screen pixels from the window's top left; false before the
    // application exists.
    static bool GetMouseCursor(int& x, int& y);
    // The game's own mouse look (the engine data's [game] camera-mouse-turn-per-count and
    // camera-pitch-limit): radians the camera turns per mouse count at sensitivity 1, and the
    // pitch the driving camera keeps within (+-).
    static constexpr float CameraTurnPerMouseCount = 0.003f;
    static constexpr float DrivingCameraPitchLimit = 0.4488f;

    // The driving camera follows the vehicle with this id instead of the player's (e.g. a
    // teammate's while the player's is destroyed); the player's controls still drive the
    // player's own. -1 gives the player's back, and so does the vehicle's end. False when it is
    // not a vehicle (logged by EngineProtocol).
    static bool SetCameraVehicle(int objectId);

    // The id of the vehicle or static gun under the cursor (the ray from the player's camera, a
    // wheel counted as its vehicle), as the player truck's aiming picks it - the player's own
    // truck too. -1: nothing, or not in the game (a menu, a cinematic).
    static int GetCursorObjectId();

    // The target info (name, health and distance of what the player aims at) shows the object
    // with this id instead (-1: nothing), with or without the player's truck, e.g. what a player
    // whose truck is destroyed looks at; it shows only living vehicles and guns. False when it
    // cannot (logged by EngineProtocol). ClearTargetInfoObject: the player's target again.
    static bool SetTargetInfoObject(int objectId);
    static void ClearTargetInfoObject();

    // The game takes the vehicle with this id as the player's truck (Lua GetPlayerVehicle(), so
    // the level scripts and cutscenes, the locations, the target info) while the player's keys
    // still drive, and the driving camera still follows, the player's own; -1: the own one
    // again. It ends by itself when the game gives the player another truck or a new level
    // starts. False when it cannot (logged by EngineProtocol).
    static bool SetPlayerVehicleStandIn(int objectId);
    // The stand-in's id; -1 for none.
    static int GetPlayerVehicleStandIn();
    // The player's own truck: the one behind a stand-in, else the player's; -1: none.
    static int GetOwnPlayerVehicleId();

    // Opens the inventory window as the player's "take" by chests does when nothing was taken.
    // False before the first "take" (EngineProtocol learns the HUD panel from it) or when it
    // cannot.
    static bool OpenInventoryWindow();
    // The object id of the vehicle the open inventory window shows; -1 while it is closed.
    static int GetInventoryWindowVehicleId();
    // The player drags an item between item windows.
    static bool IsDraggingItem();
    // The open inventory window filled again as its opening fills it (the chests near its vehicle
    // into the vehicle's ground, shown). Only an empty ground: EngineVehicle::CloseGround first.
    // False (logged) when the window is closed, its ground is not empty, an item is dragged or
    // removed objects wait for their deletion (IsRemovingObjects).
    static bool FillInventoryWindow();
    // Objects removed this frame (LuaGameObject::Remove, the game's own removals) wait for the
    // frame's deletion pass; they still lie in their chests and repositories until then.
    static bool IsRemovingObjects();
    // The game's deletion pass now, as the server's update runs it once a frame: the removed objects are deleted (false:
    // not run, inside the objects' update). Game thread, outside the level's tick.
    static bool DeleteRemovedObjects();

    // False: from now on the towns' storages (EngineTown::GetStorage) fill only through
    // EngineTown::PutIntoStorage - a level's file loads them empty and the towns make no guns for
    // them (a co-op client: its storages are the host's). True (as the game starts): the game
    // fills them. Before the level loads; false when the engine cannot be patched (logged).
    static bool SetTownStoragesFilledByGame(bool filled);

    // False: the game stops burning its player's truck's fuel, which then changes only by what writes
    // it (EngineVehicle::SetFuel, a workshop's refuel, a script); EngineVehicle::BurnFuel burns nothing
    // then too. True (as the game starts): it burns. False returned when the engine cannot be patched
    // (logged). Game thread.
    static bool SetPlayerFuelBurn(bool burns);
    // The marks of the player's truck and the coloured vehicles (EngineVehicle::SetHudColor) placed again on
    // the level map while it is shown. The game does it only as the map is shown: for a world that runs
    // behind the map, call it each level tick. False when not available (logged once).
    static bool UpdateShownLevelMap();

    // The name of the player profile in use (data\profiles\<name>, the main menu's Change
    // Profile); empty when there is none.
    static std::string GetProfileName();
    // Makes the profile of that name the one in use, as Change Profile's Select does (the one in
    // use saved first). False: no such profile (or no profiles yet).
    static bool SetProfile(const std::string& name);
    // Renames the profile in use, its folder too (EngineProtocolProfileRename). Main menu only.
    static EngineProtocolProfileRename RenameProfile(const std::string& name);

    // Loads the animated models of these ids (data\models\animmodels.xml) that are not loaded, as a
    // level's servers file loads its own, keeping every loaded one (a model window's model stays
    // valid); a short wait while their files load. A level loads only the models its map names (the
    // main menu's only those of its scene) and its load keeps only those: load them again after
    // one, before a model window shows one. How many were loaded; -1 when they cannot be (logged).
    static int LoadAnimatedModels(std::span<const char* const> modelNames);
    // The animated model of this id (data\models\animmodels.xml) is loaded.
    static bool IsAnimatedModelLoaded(const char* modelName);
    // The camera's mode, when it is a town's, back to driving's (a level's load does not reset it). True when
    // it was a town's.
    static bool ResetTownCameraMode();

    // What one side (belong, data\gamedata\relationship.xml) thinks of another, as the game's
    // relationship manager says now (scripts change it); Unknown without a level.
    enum class Relationship
    {
        Unknown = 0,
        Enemy = 1,
        Neutral = 2,
        Ally = 3,
        Own = 4,  // the same belong
    };
    static Relationship GetRelationship(int belong, int otherBelong);

    // Sides of data\gamedata\relationship.xml: the player's (its trucks, the caravan's) and the
    // bandits' (enemies of the player).
    static constexpr int PlayerBelong = 1100;
    static constexpr int BanditsBelong = 1001;

    // The sides' range (relationship.xml: 1000 .. 1200); false without a level.
    static bool GetSideRange(int& minimum, int& maximum);
    // The tolerance behind a relationship: a pair of sides has one, from 0 to 3 (4 for the same
    // side); false without a level or for a side outside the range. SetTolerance writes it as Lua
    // SetTolerance does, without ToleranceChangeEvent.
    static bool GetTolerance(int belong, int otherBelong, float& tolerance);
    static bool SetTolerance(int belong, int otherBelong, float tolerance);
};
