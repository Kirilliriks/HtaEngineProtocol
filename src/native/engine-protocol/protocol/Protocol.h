// Protocol.h
//
// Everything EngineProtocol needs to know about one build of the game's executable: where its
// functions and global variables are, and how its objects are laid out. Nothing in the code
// hard-codes these; they come from a data file per game build (data\engine-protocol\engine\
// *.toml, source src/game_files/engine), so another build (a community patch, another
// language) only needs another file, which engine-protocol-analyzer makes from a done one.
// ReadForRunningGame picks the done file whose code signatures (the first bytes of every listed
// function) all match the running hta.exe.
//
// Format (TOML), see the file itself for every value:
//     name = "...", game-version, language, distribution, executable-sha256 (the build it maps),
//     done = true (every value checked; false: still being filled, never used)
//     [lua]        state-variable = 0x...; <function> = { address = 0x..., code = "8B 41 08 ..." }
//                  a constant or offset: n, or { value = n, in = "section.key" } (the function whose
//                  instructions hold it: engine-protocol-analyzer reads it there in another build)
//     [objects] [prototypes] [vehicle-prototype] [server] [game] [vehicle] [chassis]
//     [complex-physic-obj] [classes] [tree] [gun]
//     [dummy-object] [sg-node-object] [physic-obj] [physic-body] [trigger] [ui] [window]
//     [list-box] [town] [quests] [player] [dialogs] [ai-param]
//                  offsets, tables, and the engine functions known so far
//     [hooks]      the engine functions EngineProtocol patches
//     [renderer]   optional: the renderer plugin's functions (RenderPresent / RenderReset)
//     [input]      optional: the input plugin's functions (MouseInput)
// The file is also the map of the engine: every function, class field and global variable found
// in hta.exe is listed in the section of its engine class, used or not (CONTRIBUTING.md). Every
// function there ({ address, code }) is a code signature too.

#pragma once

#include "EngineProtocolApi.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct Protocol
{
    // Expected bytes at an address of the executable; all of them must match before the data
    // is used.
    struct CodeSignature
    {
        std::string name;
        std::uintptr_t address = 0;
        std::vector<std::byte> bytes;
    };

    // An engine function EngineProtocol patches (CodePatcher): its address and its first
    // instructions. Those bytes are checked before patching and moved into the trampoline, so
    // they must be whole instructions, at least 5 bytes, without anything that depends on where
    // it runs (no relative jumps or calls).
    struct PatchedFunction
    {
        std::uintptr_t address = 0;
        std::vector<std::byte> code;
    };

    // A byte change of the engine's code (CodePatcher::Replace), from the engine data's { address, code, patch }:
    // code is what is there, patch what it becomes (no longer than code).
    struct BytePatch
    {
        PatchedFunction code;
        std::vector<std::byte> patch;
    };

    // The Lua 5.0 C API inside the executable, in the order of EngineProtocolLuaApi.
    struct LuaApi
    {
        std::uintptr_t stateVariable = 0;  // global variable holding the game's lua_State*
        std::uintptr_t getTop = 0;
        std::uintptr_t setTop = 0;
        std::uintptr_t remove = 0;
        std::uintptr_t insert = 0;
        std::uintptr_t pushValue = 0;
        std::uintptr_t type = 0;
        std::uintptr_t isNumber = 0;
        std::uintptr_t toNumber = 0;
        std::uintptr_t toBoolean = 0;
        std::uintptr_t toString = 0;
        std::uintptr_t toUserData = 0;
        std::uintptr_t pushNil = 0;
        std::uintptr_t pushNumber = 0;
        std::uintptr_t pushLengthString = 0;
        std::uintptr_t pushClosure = 0;
        std::uintptr_t pushBoolean = 0;
        std::uintptr_t getTable = 0;
        std::uintptr_t rawGet = 0;
        std::uintptr_t rawGetInteger = 0;
        std::uintptr_t newTable = 0;
        std::uintptr_t setTable = 0;
        std::uintptr_t rawSet = 0;
        std::uintptr_t rawSetInteger = 0;
        std::uintptr_t protectedCall = 0;
    };

    // Lua 5.0's coroutines ([lua] newthread, xmove, resume, yield) and what lua_yield checks: a trigger's script on a
    // thread of its own, which can pause at a message box (engine/ScriptThreads).
    struct LuaThreads
    {
        std::uintptr_t newThread = 0;          // lua_State* lua_newthread(L): also pushed on L
        std::uintptr_t move = 0;               // void lua_xmove(from, to, int n): the n top values of from onto to
        std::uintptr_t resume = 0;             // int lua_resume(L, int nargs): 0 ended or yielded, else the error's
        std::uintptr_t yield = 0;              // int lua_yield(L, int nresults)
        std::uint32_t stateCCalls = 0;         // lua_State -> uint16: the C calls (lua_call, lua_pcall) running on it
        std::uint32_t stateCallInfo = 0;       // lua_State -> CallInfo* of the running call
        std::int32_t callInfoCallerState = 0;  // CallInfo -> its caller's state byte (in the CallInfo before it)
        std::uint8_t callInfoC = 0;            // the state's bit of a C function's call
        std::uintptr_t showMessageBox = 0;     // [ui] lua-show-msg-box: the method MsgManager:ShowMsgBox calls
    };

    // The object container's functions EngineProtocol calls (its table and fields: hta::ObjContainer).
    struct ObjectTable
    {
        std::uintptr_t fullNamesEntry = 0;   // string& __thiscall (map)::operator[](const string& name)
        std::uintptr_t getShownName = 0;     // string* __thiscall GetShownName(string* out, int objectId), ret 0x8
        // the names the interface creates its window objects with (char* constants handed to
        // CreateNewObject unchanged): ObjectCreatedEvent's interfaceObject
        std::uintptr_t vehicleToSellName = 0;  // "VehicleToSell" (a workshop's swap / deal truck)
        std::uintptr_t viewObjectName = 0;     // "TempObj" (an object view's model)
    };

    // The player profiles ([profiles]).
    struct Profiles
    {
        std::uintptr_t savesManagerLoadInfos = 0;         // void __stdcall LoadInfos(SavesManager*)
        std::uintptr_t newAutoSaveFolderName = 0;  // string* __stdcall GetNewAutoSaveFolderName(SavesManager*, string* out)
        std::uintptr_t newSaveFolderName = 0;      // string* __stdcall GetNewSaveFolderName(SavesManager*, string* out)
        std::uintptr_t deleteSavedGame = 0;        // int __stdcall DeleteSaveGame(SavesManager*, const string* saveName)
        std::uint32_t profileFolder = 0;  // Profile -> engine string: its folder
        std::uint32_t profileName = 0;  // Profile -> engine string: its name
    };

    // The world's weather manager ([weather]).
    struct Weather
    {
        std::uint32_t managerOffset = 0;    // world -> the weather manager
    };

    // The game's interface (hta.exe "truxx\engine\ui", "truxx\game\UiManager"): its UI manager,
    // the engine core's class factory, and the engine functions the UI API calls.
    struct UserInterface
    {
        std::uint32_t windowFocus = 0;               // root window -> Wnd* the keyboard focus (itself: none)
        std::uintptr_t keyboardWindow = 0;           // Wnd* __thiscall (root window)::GetKeyboardWindow(Wnd* focus), ret 0x4
        std::uint32_t messageType = 0;               // UI message -> int32 type
        std::uint32_t messageSender = 0;             // UI message -> Wnd*
        std::uint32_t messageTarget = 0;             // UI message -> Wnd*
        std::uint32_t messageCommandType = 0;        // UI message -> int32
        std::uint32_t commandMessageType = 0;        // the type of a command message
        std::uint32_t resourceFile = 0;              // window resource info -> engine string
        std::uint32_t resourceId = 0;                // window resource info -> int32
        std::uint32_t resourceClass = 0;             // window resource info -> engine string
        std::uintptr_t loadLayout = 0;               // bool __fastcall LoadDialog(Wnd*, const string& file)
        std::uint32_t hudCounter = 0;                // the HUD -> CounterWnd*, its quest countdown
        // UI manager function table -> void AddFadingMessageById(const CStr* id, const vector<AIParam>*)
        std::uint32_t mainMenuVersionLabel = 0;       // main menu -> Wnd* its top-left build line
        std::uint32_t renderer = 0;                   // application -> the renderer (dxrender9's device wrapper)
        std::uint32_t rendererUiToScreenFunction = 0;  // its function table: void UiToScreen(float* x, float* y)
        std::uint32_t rendererScreenWidth = 0;        // renderer -> int32 the screen's width in pixels
        std::uint32_t rendererScreenHeight = 0;       // renderer -> int32 its height
        // the model windows ([model-window]: ModelWnd, its ItemModelWnd and NpcModelWnd)
        // int __thiscall (ItemModelWnd)::CreateFromPattern(Wnd* pattern, bool), ret 0x8
        // the animated models' server ([animated-models]): its read items applied as read-items does
        std::string animatedModelsItemFilePrefix;
        std::string animatedModelsDefinitionsFile;
        // void item-set-base-translation(ItemModelWnd* in ecx, const float translation[3] in eax)
        // int item-set-model(ItemModelWnd* in esi, const string* modelName in eax, int skin, int cfg), ret 0x8
        std::uintptr_t modelWindowPlayAnimation = 0;  // int __thiscall (animation player)::Play(int id), ret 0x4
        // the digit windows ([digital-window]: ElectronicDigitalWnd)
        // int create-from-pattern(ElectronicDigitalWnd* in eax, Wnd* pattern, bool deletePattern), ret 0x8
        // bool (int number in eax, ElectronicDigitalWnd*, bool append, int width, bool leadingZeros), ret 0x10
        std::uint32_t radarLineWindow = 0;              // line record -> Wnd*
    };

    // The game's texts ([ui-strings]): one id -> text table (UiStrings) for the whole game, the
    // string files data\if\strings\*.xml loaded into it, and the extensions' own text files.
    struct UiStrings
    {
        std::uintptr_t variable = 0;      // global UiStrings* (the application's)
        std::uint32_t mapOffset = 0;      // UiStrings -> std::map<string, string>
        std::uintptr_t mapLowerBound = 0; // node* __thiscall (map)::LowerBound(const string& key)
        std::uintptr_t mapKeyLess = 0;    // bool __fastcall KeyLess(const string* a, const string* b)
    };

    // The cinematics ([cinematic]): the skip key's impulse and the game events of a cinematic's end.
    struct Cinematic
    {
        std::uint32_t skipImpulse = 0;      // IM_CINEMATIC_SKIP (what the skip handler gets)
        std::int32_t skippedGameEvent = 0;  // GE_SKIP_CINEMATIC
        std::int32_t endedGameEvent = 0;    // GE_END_CINEMATIC
        std::uint32_t pathsQueued = 0;      // cinematic camera -> int32: the camera paths after the playing one
        std::int32_t endedState = 0;        // the phase from its end on
        PatchedFunction skipMessageImpulse;  // IM_CINEMATIC_SKIP_MSG's handler, replaced by SetLineSkip
        std::uintptr_t fadeTime = 0;        // float __thiscall FadeTime(int phase), ret 0x4
        std::uint32_t waitWhenStop = 0;     // cinematic camera -> byte: the item being set up waits at its end
    };

    // The cinematic lines' records ([cinema-lines]).
    struct CinemaLines
    {
        std::uintptr_t find = 0;               // void find(map in ecx, const int32* id in ebx, node** out in eax)
        std::uint32_t firstMap = 0;            // container -> std::map<int32, record*>, looked up first
        std::uint32_t secondMap = 0;           // ... then this one
        std::uint32_t mapHead = 0;             // map -> its head node (end())
        std::uint32_t nodeValue = 0;           // node -> record*
        std::uint32_t recordVoice = 0;         // record -> char*: its voice's file
        std::uint32_t recordTime = 0;          // record -> int32 seconds (-1: defaultTime)
        std::int32_t defaultTime = 0;
    };

    // What fired a trigger ([trigger] noted-objects-*): the object ids its game events noted since
    // its last run (std::vector<int32>, cleared after the run).
    struct Location
    {
        std::uintptr_t getRadius = 0;   // float __thiscall GetRadius() of the sphere
    };

    // The application's sound system ([sound]; its volumes' console variables: hta::ConsoleVariables).
    struct Sound
    {
        std::uint32_t setVolumeFunction = 0;       // its function table -> void SetVolume(int category, int)
        std::uint32_t setMusicVolumeFunction = 0;  // its function table -> void (int volume), the music's
    };

    // The game's application object and what EngineProtocol calls on it.
    struct Application
    {
        // bool LoadMap(application in ecx, const string* name in eax, int, int, int), ret 0xC
        // void __thiscall PostMessage(int message, int, int, int, int, const string*, const data*), ret 0x1C
        // int __thiscall SendMessage(the same arguments), ret 0x1C: handled at once
        std::uint32_t quitToMainMenuMessage = 0;  // the in-game menu's "Quit to Main Menu" (leaves the level)
        std::uint32_t quitGameMessage = 0;        // the main menu's Quit (the game ends)
        std::uint32_t loadWindowMessage = 0;      // the menus' Load Game (the load window)
        std::uint32_t gameMenuClosedMessage = 0;  // the in-game menu closed (posted first by that quit)
        std::uint32_t townWindowMessage = 0;      // the town's window, for the town of the first number
        // void __thiscall Unpause() (undoes the pause hook's function)
        std::uintptr_t unpause = 0;
        std::int32_t cinematicGameMode = 0;    // the game mode while a cinematic plays
        std::uint32_t cameraModeDriving = 0;
        std::uint32_t cameraModeTown = 0;
        std::uintptr_t cameraViewLookAt = 0;  // void __thiscall LookAt(const Vector3* point), ret 0x4
        std::uintptr_t singleInstanceMutex = 0;  // HANDLE variable: WinMain's single-instance mutex
    };

    // What the target info shows and how the player vehicle's aiming picks it ([target-info]).
    struct TargetInfo
    {
        std::uint32_t nodeQueryFunction = 0;    // picked node function table: void Query(int type, void**)
        std::uint32_t nodeQueryObjectType = 0;  // the type Query gets the node's object holder with
        std::uint32_t pickedObject = 0;         // that holder -> Obj*
    };

    // The level's turrets (StaticAutoGuns): what a controlled turret's update runs instead of its
    // own, and its gun's slot name.
    struct StaticAutoGun
    {
        std::uintptr_t baseUpdate = 0;   // [physic-obj] update
        std::uintptr_t gunSlotName = 0;  // global engine string "CANNON"
    };

    // The player ([player]): the Player object and its vehicle.
    struct Player
    {
        std::uintptr_t vehicleNamePrefix = 0;  // char*: how the name of every player's truck begins
        std::uint32_t moneyWindowValue = 0;  // PlayerMoneyWnd -> Wnd* wndValue, its text the money
    };

    // The cinematic's panel of lines ([cinema-panel]).
    struct CinemaPanel
    {
        std::uintptr_t find = 0;  // CinemaPanel* find(), plain ret: the panel window (null: none)
        std::uintptr_t draw = 0;  // int __thiscall Draw(void* context), ret 0x4: its lines, then [window] draw
    };

    // The infection zones and the gangs they send ([infection-zone], [infection-team]).
    struct InfectionZones
    {
        std::uintptr_t polygonContains = 0;  // bool __thiscall Polygon::Contains(const float point[2]), ret 0x4
        std::uint32_t polygon = 0;           // InfectionZone -> its Polygon
    };

    // The arguments of a Lua method binding (int __thiscall n_*(sArgStack& arguments), [lua]
    // argument-stack-*): what a patched binding reads before it runs.
    struct LuaArguments
    {
        std::uintptr_t vehicleClassName = 0;  // "Vehicle": what the vehicle bindings pass to GetObject
        std::uintptr_t physicObjClassName = 0;  // "PhysicObj": what the physics objects' bindings pass
    };

    // The physics level of detail of vehicles ([vehicle] physics-*, see VehicleHooks::SetPhysicsAnchor).
    struct VehiclePhysics
    {
        // the fuel burn of Vehicle::Update (a player-controlled vehicle's only)
        PatchedFunction fuelBurnScale;               // float value of the image (1e-6), patched by SetPlayerFuelBurn
    };

    // The impulse manager's input events ([game-impulse]).
    struct GameImpulse
    {
        std::uint32_t eventType = 0;         // InputEvent -> int32: 7 key down, 8 key up, 0xA..0xC buttons, 0xF wheel
        std::uint32_t eventButtonState = 0;  // InputEvent -> uint16: a mouse button's state (nonzero: pressed)
        std::uint32_t eventCharacter = 0;    // InputEvent -> byte: the character a key types (0: none)
        std::uint32_t eventKeyCode = 0;      // InputEvent -> byte: a key's DirectInput code
        // the impulses of the player's actions (SetPlayerActionsBlocked)
        std::vector<std::uint32_t> driveImpulses;
        std::vector<std::uint32_t> fireImpulses;
        std::vector<std::uint32_t> inventoryImpulses;
        std::uint32_t handBrakeImpulse = 0;  // IM_CAR_HAND_BREAK (SetPlayerHandBrakeHeld)
    };

    // The physics objects ([physic-obj], [physic-body]): what PhysicsObjectMovedEvent reads; and
    // where a box goes by a truck ([chest] find-free-place).
    struct PhysicObject
    {
        std::uint32_t bodies = 0;                     // PhysicObj -> PhysicBody** (main body first; null: none)
        std::uint32_t bodyFlags = 0;                  // PhysicBody -> int32 flags
        std::uint32_t bodyDisabledFlag = 0;           // in them: asleep
        std::uintptr_t findFreePlace = 0;             // [chest]: bool __fastcall (center, bool, radius, place*, check, int, set*), ret 0x14
    };

    // A DummyObject's model box ([dummy-object] model-*): IsInModelBox.
    struct DummyObject
    {
        std::uint32_t modelHolder = 0;        // DummyObject -> the model's holder (its physics body)
        std::uint32_t modelNodeFunction = 0;  // holder's function table: node* __thiscall GetModelNode()
        std::uint32_t boxMin = 0;             // node -> 3 floats: the box in the object's own space
        std::uint32_t boxMax = 0;             // node -> 3 floats
    };

    // A vehicle's parts that break off ([vehicle] wheels-*, [complex-physic-obj] part-slot-name,
    // contour-shown, hide-contour):
    // what VehiclePartLostEvent and LoseVehiclePart read.
    struct VehicleParts
    {
        std::uint32_t wheelBroken = 0;       // Wheel -> byte: it was shot
        std::uintptr_t chassisSlotName = 0;  // global: the string object "CHASSIS" (its char* first)
        std::uint32_t objectDeadMessage = 0;  // SetDead's notice to the interface (SendMessage)
        std::uint32_t contourShown = 0;      // ComplexPhysicObj -> byte: the HUD's contour is on
    };

    // The towns ([town]): the functions the town API calls.
    // The town dialog ([town-dialog]): the towns whose leave asks the level's scripts.
    struct TownDialog
    {
        std::uint32_t windowId = 0;                   // the UI manager's window id of the dialog
    };

    // A town's messages ([town]; its fields, gate, paths and horn checks: hta::Town, hta::Relationship).
    struct Town
    {
        std::uint32_t nearbyTownMessage = 0;      // UI message (town id, near): the HUD's horn icon
    };

    // A town's workshop ([workshop]): its services, its trade and skin windows, the truck deal
    // (its articles and storages: hta::Workshop, hta::Article).
    struct Workshop
    {
        // its services ([workshop] service-*, WorkshopService)
        std::uint32_t serviceItemUnitsFunction = 0;   // ... function table: int GetUnits()
        std::uintptr_t repairItemFunctionTable = 0;   // the repair list's item's function table
        std::uint32_t repairItemFunctions = 0;        // its entries (the refuel's and the recharge's too)
        std::uintptr_t refuelItemFunctionTable = 0;   // the refuel list's item's function table
        std::uintptr_t rechargeItemFunctionTable = 0; // the recharge list's item's function table
        // the skin window ([workshop] skin-*)
        std::uint32_t skinCount = 0;                  // skins 0 .. skinCount - 1
        // the exchange window ([workshop] trade-*) and an item's price
        std::uint32_t tradeDealCommand = 0;           // the handler's command of "deal"
        // the exchange of a cabin or basket as the window's deal runs it ([workshop] exchange-part ...)
        std::uint32_t tradeWindowSoldItems = 0;       // window -> std::map<int, ItemDesc*> the sold trunk items
        std::uint32_t tradeWindowSize = 0;            // bytes of the window exchange-part reads
        // its lists and price, as its opening and refresh make them (TradeWindow)
        std::uint32_t tradeWindowWorkshopItemsAtOpen = 0;  // window -> std::map<int, ItemDesc*> ...
        std::uint32_t tradeWindowPlayerItems = 0;
        std::uint32_t tradeWindowWorkshopItems = 0;
        // the exchange of the whole truck as the window's deal runs it ([workshop] sell-trunk-items ...)
        std::int32_t vehiclesStorageKind = 0;         // GetStorage's kind of the trucks for sale
        std::uintptr_t itemSellShareVariable = 0;     // float: a sold item's share of its price
    };

    // Taking chests ([vehicle] take-from-ground, [inventory-ui]): what the inventory API calls.
    struct Inventory
    {
        std::uintptr_t dropGunChance = 0;       // float: the chance of a dying vehicle's gun to go into its chest
        // what the HUD's take shows ([inventory-ui]): the fading messages' application message and its numbers
        std::uint32_t fadingMessageRequest = 0;
        std::uint32_t itemPickupFadingMessage = 0;
        std::uint32_t itemsLeftFadingMessage = 0;
        std::uint32_t itemsLeftImpulse = 0;
        std::uintptr_t motherPanelCommand = 0;  // bool __thiscall MotherPanel::OnCommand(int, int), ret 0x8
        std::uintptr_t motherPanelFunctionTable = 0;
        std::uintptr_t truckWindowFunctionTable = 0;  // InventoryWnd: the shown vehicle's slots and trunk
        // dragging items between windows ([inventory-ui] item-*, drag-message-*)
        std::uint32_t itemGiveMessage = 0;        // the item windows' message: give the dragged item
        std::uint32_t dragMessageItem = 0;        // message data -> ItemDesc
        std::uint32_t repositoryWindowShopKind = 0;
    };

    // The quests ([quests]): their states (QuestStateManager) and names (QuestManager).
    struct Quests
    {
        std::uint32_t statesBegin = 0;            // QuestStateManager -> std::vector<QuestState*> (by quest id)
        std::uint32_t statesEnd = 0;
    };

    // The towns' jobs ([dynamic-quests]; DynamicQuests).
    struct DynamicQuests
    {
        std::uintptr_t types = 0;       // the types' names: engine strings (text pointer first)
        std::uint32_t typeSize = 0;     // bytes of one
        std::uint32_t typeCount = 0;
        std::uint32_t convoyMaxDistance = 0;  // the convoy's prototype -> float: the vehicle's distance its update allows
        std::uintptr_t countKillForHunts = 0;  // void __fastcall CountKillForHunts(int belong)
    };

    // The rest of the player's story ([player] quest-items-*, [dialogs] npc-class-name, [trigger]
    // variables, [ai-param], [story]; an npc's spoken count is in the layouts).
    struct Story
    {
        std::uint32_t questItemsBegin = 0;       // Player -> std::vector<CStr> (12 bytes each), its begin
        std::uint32_t questItemsEnd = 0;
        std::uintptr_t npcClassName = 0;         // "Npc": what the npc's bindings pass to GetObject
        std::uintptr_t triggerClassName = 0;     // "Trigger"
        std::string historyWindowName;           // the journal's histories: their window's uiwindows.xml id
        std::string booksWindowName;             // ... its books'
    };

    // The towns' storages ([workshop] storages, [repository] load and items, [objects] affixes;
    // Workshop): what a co-op host reads and a client fills.
    struct Storages
    {
        std::uintptr_t storageKindOf = 0;         // int __fastcall StorageKindOf(int resourceType)
        std::uint32_t objectPrefixes = 0;         // object -> std::vector<int> affix ids (allocator first)
        std::uint32_t objectSuffixes = 0;
        std::uintptr_t affixManagerVariable = 0;  // global: [[it] + affixManagerOffset] is the affix manager
        std::uint32_t affixManagerOffset = 0;
    };

    // The talks with npcs ([dialogs]): TalkWithNpcDlg's fields and its SetupForNpc ([ui]
    // talk-with-npc-setup), which the API's TalkWithNpc calls; the conversation's npc and flags,
    // a reply's fields and the runner of its script (the API's RunNpcScript).
    struct NpcTalk
    {
        std::uintptr_t replyLineFunctionTable = 0;  // a reply line's function table (its class)
        // the talk window's Lua globals a result run without that window switches off
        std::vector<std::string> windowFunctions;
        std::vector<std::string> windowTables;
        std::uintptr_t npcAnswer = 0;         // Reply* npc-answer(Reply* in eax, RepliesManager* in edx, Npc* in ecx)
        std::uintptr_t repliesPushBack = 0;   // void replies-push-back(vector* in eax, Reply* const* in edi)
        // the bar's people: its NpcList's NpcButtons
    };

    // The item tooltip (ItemInfoWnd, [item-info]): its lines and what fills them; the rest is in the layouts.
    struct ItemInfo
    {
        // the engine's line id of each EngineProtocolItemInfoLine (Other: none)
        std::uint32_t lineIds[EngineProtocolItemInfoLine_Count]{};
    };

    // The HUD's colours of chosen vehicles (SetVehicleHudColor): the radar's ally truck picture
    // ([radar]), the level map's player mark ([local-map]), the renderer's textures ([ui]).
    struct HudColors
    {
        std::string radarAllyVehicleImage;        // [radar] ally-vehicle-image: its file
        std::uint32_t mapPlayerMark = 0;          // LocalMapWnd -> PlayerMarkWnd*
        std::string mapPlayerMarkClassName;       // the mark's class
        std::uint32_t mapPlayerMarkTexture = 0;   // PlayerMarkWnd -> int32 its texture id
        std::string mapPlayerMarkImage;           // the mark's picture: its file
        std::uint32_t mapPlayerMarkRotation = 0;  // PlayerMarkWnd -> float radians
        std::uint32_t mapView = 0;                // LocalMapWnd -> its view (world-to-map's ebx)
        std::uintptr_t normalize = 0;             // void __thiscall (vector)(Vector3* out), ret 0x4
        std::uintptr_t orientDirection = 0;       // void OrientDirection(Vector3* in ecx, const Vector3* axes in edx)
        std::uint32_t targetInfoObjectId = 0;     // TargetInfoWnd -> int32 the target's object id
        std::uint32_t targetInfoNameWindow = 0;   // TargetInfoWnd -> Wnd* its name line
        std::uint32_t rendererLoadTexture = 0;    // renderer function table: int* LoadTexture(int* id, const string&, int)
        std::uint32_t rendererAddTextureReference = 0;  // void AddTextureReference(int* id)
        std::uint32_t rendererReleaseTexture = 0;       // void ReleaseTexture(int* id)
    };

    // The level map's nav points ([nav-points]): the manager's map of points and a point's fields.
    struct NavPoints
    {
        std::uint32_t nodeValue = 0;           // node -> NavPoint*
        std::uint32_t pointType = 0;           // NavPoint -> int32
        std::uint32_t pointLevel = 0;          // NavPoint -> string (char* first)
        std::uint32_t pointPosition = 0;       // NavPoint -> 3 floats
        std::int32_t userLocationType = -1;    // the player's own mark's type
    };

    // The level map's fog of war ([map-visibility]): the LevelInfoManager's grid per level.
    // A gun's shot and the physics' geoms ([gun] bullet-launcher-shoot, [collisions]): GunShotEvent,
    // FireGunShot's rewound hits.
    // The shots' collisions (the physics library's geoms and bodies) and the launchers' Shoot functions
    // (a gun's own functions and fields: hta::Gun).
    struct Shots
    {
        std::uintptr_t geomCollide = 0;       // int __fastcall dCollide(geom, geom, flags, contacts, stride), ret 0xC
        // the launchers whose shell flies ([gun] rocket-launcher-shoot ..)
        std::uint32_t shootFunction = 0;      // Gun function table -> void Shoot()
        std::uintptr_t rocketLauncherShoot = 0;
        std::uintptr_t plasmaBunchLauncherShoot = 0;
        std::uintptr_t mortarShoot = 0;
        std::uintptr_t minePusherShoot = 0;
    };

    // The caravans' and vagabonds' teams ([caravan-team]).
    struct CaravanTeam
    {
        std::uintptr_t moveOutDistance = 0;           // global float
    };

    // The engine's file system ([files]).
    struct Files
    {
        std::uint32_t readMode = 0;  // FileSystem::OpenFile's mode for reading
    };

    // The game's crash handler ([stackwalker]): the names of a crash's files, picked at start-up.
    struct Stackwalker
    {
        std::uintptr_t init = 0;          // checked only: the function that picks the names
        std::uintptr_t logPath = 0;       // global char[]: the crash's .log
        std::uintptr_t dumpPath = 0;      // global char[]: the crash's .dmp
        std::uintptr_t gameLogPath = 0;   // global char[]: the crash's copy of ExMachina.log
        std::uint32_t pathCapacity = 0;   // the bytes each of the three holds
    };

    struct WorldCells
    {
        std::uintptr_t markOnScreen = 0;       // checked only: the draw's marking
        std::uint32_t maxRings = 0;            // the rings around the camera's cell the draw marks at most
        std::uint32_t onScreen = 0;            // world -> the first cell's on-screen byte
        std::uint32_t cellSize = 0;            // bytes from one cell to the next
        std::uint32_t cellsPerRow = 0;         // and as many rows
        std::uintptr_t cellScaleVariable = 0;  // global float: cells per metre
    };

    struct Hooks
    {
        PatchedFunction serverInit;             // Server::Init (a level is set up)
        PatchedFunction updateObjects;          // ObjectContainer::Update (a level's frame)
        PatchedFunction passToMap;              // ObjectContainer::PassToMap (the player's vehicle to another map)
        PatchedFunction passageCollect;         // PassageData::Collect (what passes to another map)
        PatchedFunction setGameTime;            // the container's clock set (Lua SetGameTime, a saved game's load)
        PatchedFunction createObject;           // ObjectContainer::CreateNewObject
        PatchedFunction registerObject;         // ObjectContainer::RegisterObjectWithId
        PatchedFunction luaCreateObject;        // the Lua binding of g_ObjCont:CreateNewObject
        PatchedFunction freeSlot;               // SlotTable::FreeSlot (an object leaves the object table)
        PatchedFunction resetSlots;             // SlotTable::Reset (a level's kept objects leave it)
        PatchedFunction spawnWanderer;          // WanderersManager::SpawnRandomWanderer
        PatchedFunction settlementSpawnVehicle;  // Settlement::SpawnVehicle
        PatchedFunction infectionZoneUpdate;    // InfectionZone::Update
        PatchedFunction barricadeLoadFromXml;   // Barricade::LoadFromXml (Barricades)
        PatchedFunction staticAutoGunThink;     // StaticAutoGun::Think (StaticAutoGuns)
        PatchedFunction staticAutoGunDamage;    // StaticAutoGun::Damage
        PatchedFunction staticAutoGunDie;       // StaticAutoGun::Die
        PatchedFunction infectionTeamThink;     // InfectionTeam::Think
        PatchedFunction dialogHelloReply;       // [dialogs] hello-reply
        PatchedFunction dialogNpcAnswerCall;    // on-player-pick's call of [dialogs] npc-answer
        PatchedFunction dialogPlayerReplies;    // [dialogs] player-replies
        PatchedFunction dialogJobLineReply;     // [dialogs] job-line-reply
        PatchedFunction cinemaPanelBaseDrawCall;  // the cinema panel's Draw's call of [window] draw
        PatchedFunction vehicleSetDestination;  // Vehicle::SetDestination
        PatchedFunction teamDecisionStep;       // the team's decision matrix step
        PatchedFunction triggerUpdate;          // Trigger::Update
        PatchedFunction triggerActivate;        // Trigger::Activate
        PatchedFunction triggerDeactivate;      // Trigger::Deactivate
        PatchedFunction boss02Update;           // Boss02::Update
        PatchedFunction boss02ArmUpdate;        // Boss02Arm::Update
        PatchedFunction boss04Update;           // Boss04::Update
        PatchedFunction boss04DroneUpdate;      // Boss04Drone::Update
        PatchedFunction objectDamage;           // Obj::Damage
        PatchedFunction boss04DroneDamage;      // Boss04Drone::Damage
        PatchedFunction boss04StationDamage;    // Boss04Station::Damage
        PatchedFunction partPlayAction;         // VehiclePart::PlayAction
        PatchedFunction bossLoadExplode;        // BossMetalArmLoad::Explode
        PatchedFunction bossArmTurn;            // BossArm::TurnTo
        PatchedFunction boss02NextState;        // Boss02::NextState
        PatchedFunction bossArmLoadExploded;    // BossArm::OnLoadExploded
        BytePatch animatedNodeDrawnCheck;       // SgAnimatedModelNode's step: animates only a model drawn last frame
        PatchedFunction gunSetTarget;           // Gun::SetTarget
        PatchedFunction gunReload;              // Gun::Reload
        PatchedFunction pumpMessages;           // the application's window message pump (each frame)
        PatchedFunction mainMenuSetup;          // MainMenuUI::Setup (its children, the top-left build line)
        PatchedFunction uiStringsLoadFile;      // UiStrings::LoadFile (a string file into the game's text table)
        PatchedFunction initMedia;              // the game view's media and first volumes (once, at start)
        PatchedFunction applicationRenderOn;    // the frames' render turned on (the way to the main menu)
        PatchedFunction applicationExit;        // the game's teardown after its run loop (frees the plugins)
        PatchedFunction applicationConfineCursor;  // the cursor confined to the game's window, or freed
        PatchedFunction objectMethodCall;       // the __call of every game object method (debug check, script pausing)
        PatchedFunction scriptProtectedCallCall;  // the script runner's lua_pcall (a trigger's script on a Lua thread)
        PatchedFunction assertionFailed;        // the engine's assertion handler (debug check)
        PatchedFunction dispatchUiMessage;      // the UI system delivers a message (a window's command)
        PatchedFunction loadWindowResource;     // the UI manager creates a window of uiwindows.xml
        PatchedFunction saveGame;               // the game is saved (currentmap.xml)
        PatchedFunction loadSavedGame;          // a saved game is loaded
        PatchedFunction savesManagerSaveGame;   // the save window's / quick save's save
        PatchedFunction savesManagerLoadGame;   // the load window's / quick load's load
        PatchedFunction gunSetFiring;           // a gun told to fire (or stop)
        PatchedFunction vehicleFireGun;         // a vehicle's fire order to the gun on a slot
        PatchedFunction vehicleAiFire;          // the AI orders a vehicle to shoot at a target
        PatchedFunction objectIsEnemy;          // Obj::IsEnemy: the AI's check of a target
        // the candidates' repository check (call rel32) in the AI's picks of an enemy that skip Obj::IsEnemy
        PatchedFunction findEnemiesRepositoryCall;
        PatchedFunction reportSeenEnemiesRepositoryCall;
        PatchedFunction staticAutoGunTargetRepositoryCall;
        PatchedFunction fireAtNearestTargetRepositoryCall;
        PatchedFunction openFile;               // FileSystem::OpenFile (every file the engine opens)
        PatchedFunction vehicleSetHeadlights;   // Vehicle::SetHeadlights
        PatchedFunction vehicleGetUnstuckAsked;  // the player's key asks a truck to get unstuck
        PatchedFunction uiSetMenuLook;           // the in-game menu's look on or off
        PatchedFunction vehicleSetHorn;         // Vehicle::SetHorn
        PatchedFunction hornGameEventCall;      // SetHorn's GE_PLAYER_VEHICLE_HORN (call rel32)
        PatchedFunction vehicleUpdateAim;       // Vehicle::UpdateAim
        PatchedFunction vehicleDie;             // Vehicle::Die
        PatchedFunction vehicleDamage;          // Vehicle::Damage
        PatchedFunction vehicleCollision;       // VehiclePart x VehiclePart's contact handler: a ram's damage
        PatchedFunction wheelBreak;             // Wheel::Break
        PatchedFunction vehicleProcessModifier; // Vehicle::ProcessModifier
        PatchedFunction vehicleDropChest;       // Vehicle::DropChest
        PatchedFunction vehicleLuaSetCustomControl;  // Lua vehicle:SetCustomControlEnabled
        PatchedFunction luaSetPosition;              // Lua obj:SetPosition (a physics object)
        PatchedFunction vehicleLuaSetPositionOnGround;  // Lua vehicle:SetGamePositionOnGround
        PatchedFunction vehicleSetPart;              // Vehicle::SetPart (a part on or off a slot)
        PatchedFunction vehicleSetSkin;              // Vehicle::SetSkin
        PatchedFunction vehicleUpdatePhysics;   // Vehicle::UpdatePhysicsByDistance (the physics level of detail)
        PatchedFunction landscapeCellsUpdate;   // the landscape collision grid's Update (its cells' active state)
        PatchedFunction serverPhysicsStep;      // Server::UpdatePhysics (the physics world's step of a frame)
        PatchedFunction physicsStepIsland;      // one island's solver (ODE's dInternalStepIsland)
        PatchedFunction repositoryPutIntoChest; // (Repository)::PutIntoChest
        PatchedFunction objectSetParentRepository;  // Obj::SetParentRepository (into / out of a repository)
        PatchedFunction objectSetParent;            // Obj::SetParent (a part of another object, or of none)
        PatchedFunction workshopArticleUpdateCall;  // Workshop::Update's call of Article::Update (a stock regenerates)
        PatchedFunction workshopMakeArticle;        // Workshop::MakeArticle (a ware without an article gets one)
        PatchedFunction vehicleAddItems;              // Vehicle::AddItems (Lua AddItemsToRepository)
        PatchedFunction repositoryRemoveItemsByName;  // RemoveItemsByName (Lua RemoveItemsFromRepository)
        PatchedFunction vehicleRemove;                // Vehicle::Remove (its parts)
        PatchedFunction repositoryRemoveItems;        // Repository::RemoveItems (by prototype)
        PatchedFunction removeAllObjects;             // RemoveAllObjects (a level unloaded)
        PatchedFunction vehicleAddObject;             // Vehicle::AddObject (Lua AddObjectToRepository)
        PatchedFunction workshopLoadFromXml;    // Workshop::LoadFromXml (its storages from the level's file)
        PatchedFunction repositoryLoadFromXml;  // Repository::LoadFromXml (its items from a file)
        PatchedFunction workshopGenerateGuns;   // Workshop::GenerateGuns (the town's first update)
        PatchedFunction takeAllFromChests;      // TakeAllFromChests (the HUD's "take")
        PatchedFunction inventoryWindowShow;    // bool __thiscall GroundWnd::Show()
        PatchedFunction inventoryWindowHide;    // bool __thiscall GroundWnd::Hide()
        PatchedFunction drivingCameraCall;      // the call of the driving camera's update (call rel32)
        PatchedFunction motherPanelOpenPage;    // void __thiscall OpenPage(int page in eax, bool show), ret 0x4
        PatchedFunction motherPanelShowTown;    // void ShowTown(MotherPanel* in eax)
        PatchedFunction targetInfoVehicleCall;  // the target info's call of the player's GetVehicle (call rel32)
        PatchedFunction targetInfoTargetCall;   // the target info's call of the vehicle's target (call rel32)
        PatchedFunction playerControlsVehicleCall;  // the player's controls' call of get-player-vehicle (call rel32)
        PatchedFunction pause;                  // the application's pause (menus, town, talks)
        PatchedFunction unpause;                // its end (the last pausing window closed)
        PatchedFunction breakableObjectSetState;  // BreakableObject::SetState
        PatchedFunction townOpenGate;           // Town::OpenGate
        PatchedFunction townCloseGate;          // Town::CloseGate
        PatchedFunction townOpenGateToPlayer;   // Town::OpenGateToPlayer(Vehicle*)
        PatchedFunction townCinematicEnd;       // Town's GE_SKIP / GE_END_CINEMATIC handler
        PatchedFunction townLeaveTown;          // Town::LeaveTown(Vehicle*, bool quick)
        PatchedFunction townStartEntryCinematic;  // Town::StartEntryCinematic(Vehicle*, path&) (entry / exit drive)
        PatchedFunction uiLeaveTown;              // (UI manager)::LeaveTown(bool quick): the town window's leave
        PatchedFunction motherPanelAfterLeave;    // the panel's refresh after it (panel in esi)
        PatchedFunction collisionDispatch;        // every touching pair's collision handler (0: no contacts)
        PatchedFunction collisionPass;            // the physics' collision pass (every touching pair)
        PatchedFunction cinematicSkip;          // the skip key's handler (IM_CINEMATIC_SKIP; eax, esi)
        PatchedFunction cinematicWait;          // the cinematic camera's IsWaiting(), asked before a camera item ends
        PatchedFunction dynamicQuestConvoyUpdate;    // the jobs' kinds' Update (a hunt's stays on when disabled) ...
        PatchedFunction dynamicQuestReachUpdate;
        PatchedFunction dynamicQuestDestroyUpdate;
        PatchedFunction dynamicQuestMessage;         // ... and OnMessage: every kind's base (a hunt's, a peace's) ...
        PatchedFunction dynamicQuestConvoyMessage;
        PatchedFunction dynamicQuestReachMessage;
        PatchedFunction dynamicQuestDestroyMessage;
        PatchedFunction serverRaiseGameEvent;   // Server::RaiseGameEvent(int) (GE_SKIP / GE_END_CINEMATIC ...)
        PatchedFunction cinematicPlay;          // the cinematic camera's Play(float start, int) (a cinematic starts)
        PatchedFunction cinematicFlyAround;     // the cinematic camera's FlyAround (a cinematic starts, without Play)
        PatchedFunction cinematicLuaStart;      // the camera's Lua method StartCinematic
        PatchedFunction luaUpdateCinematic;     // Lua native UpdateCinematic
        PatchedFunction luaChangeMode;          // Lua native ChangeMode
        PatchedFunction cinemaPanelAddMessage;  // Lua CinemaPanel:AddMessage
        // the workshop's services: the service page's "all" buttons, the lists' items
        PatchedFunction workshopRefuelAll;
        PatchedFunction workshopRepairAll;
        PatchedFunction workshopRechargeAll;
        PatchedFunction workshopRepairItem;
        PatchedFunction workshopRefuelItem;
        PatchedFunction workshopRechargeItem;
        PatchedFunction workshopBuySkin;
        PatchedFunction workshopSkinWindowHide;
        PatchedFunction workshopTradeWindowCommand;
        PatchedFunction workshopTradeWindowOpen;     // the exchange window opened for a part or truck
        PatchedFunction workshopTradeWindowRefresh;  // its lists and prices read again
        PatchedFunction workshopTradeWindowReset;    // its deal or cancel done
        PatchedFunction uiWindowShow;                // the UI manager's base shows a top window
        PatchedFunction uiWindowHide;                // ... hides one
        PatchedFunction hudRefreshCounter;           // the HUD adds its quest countdown or takes it out
        PatchedFunction helpShow;                    // a help window shown (every one: Lua, the help key, auto help)
        PatchedFunction itemInfoFill;                // an item tooltip makes or refreshes its lines (window in eax)
        PatchedFunction infoWindowDraw;              // a tooltip's draw, which places it at the cursor
        PatchedFunction itemWindowHighlight;         // an item slot answers the item under the mouse
        PatchedFunction itemWindowUnhighlight;       // an item slot's highlight cleared
        PatchedFunction windowMoveChildToFront;      // void __thiscall Obj::MoveChildToFront(Obj*)
        PatchedFunction itemWindowMessage;      // the item windows' messages (dragging an item)
        PatchedFunction shopBuyWare;            // the shop window's buying of a ware from its list
        // the radar's Lua methods (Radar:AllowNavPoints(...) ...)
        PatchedFunction radarAllowNavPoints;
        PatchedFunction radioFirstSee;  // a vehicle first sees another ([radio] first-see)
        PatchedFunction radarAllowVehicles;
        PatchedFunction radarAllowTurrets;
        PatchedFunction radarAllowDistances;
        PatchedFunction radarSetScanRadius;
        PatchedFunction gameImpulseInputEvent;  // GameImpulse::OnInputEvent (keys, mouse buttons -> impulses)
        PatchedFunction gameImpulseSetState;    // GameImpulse::SetImpulseState (an impulse on or off)
        PatchedFunction weatherApply;           // WeatherManager::Apply (the part of the day picked, its light set)
        PatchedFunction weatherLoadState;       // WeatherManager::LoadState (a saved game's weather and part of the day)
        PatchedFunction optionsOnHide;          // OptionsWnd::OnHide (the options window closes)
        PatchedFunction physicObjectWokeCall;   // OnBodyEnabledChanged's call when the body woke (call rel32)
        PatchedFunction physicObjectSleptCall;  // ... when it fell asleep (call rel32)
        PatchedFunction vehicleBreakOffPart;    // Vehicle::BreakOffPart (a wheel flies off, a part splinters)
        PatchedFunction vehicleBlowOffPart;     // Vehicle::BlowOffPart (a part is removed)
        PatchedFunction vehiclePartDamageGroup;   // VehiclePart::DamageGroup (a hit on a part's breakable group)
        PatchedFunction vehiclePartRepairGroups;  // VehiclePart::RepairGroups (the part's health was set)
        // the quests: the notifications of a changed state, the load of every state, the changes by
        // name (the Lua functions' work), a taken quest's time out (call rel32) and their scripts
        PatchedFunction questTaken;
        PatchedFunction questCompleteStatusChanged;
        PatchedFunction questCanBeGiven;
        PatchedFunction questStatesLoad;
        PatchedFunction takeQuestByName;
        PatchedFunction completeQuestByName;
        PatchedFunction completeQuestIfTakenByName;
        PatchedFunction failQuestByName;
        PatchedFunction failQuestIfTakenByName;
        PatchedFunction questTimeOutCall;
        PatchedFunction runQuestScript;
        // the quest items' changes, an npc's spoken count and a trigger's variable (Lua bindings)
        PatchedFunction addQuestItem;
        PatchedFunction removeQuestItem;
        PatchedFunction npcLuaSetSpokenCount;
        PatchedFunction triggerLuaSetVariable;
        // the journal's and the map knowledge's Lua bindings
        PatchedFunction journalLuaAddHistory;
        PatchedFunction journalLuaAddBook;
        PatchedFunction mapLuaAddKnownLevel;
        PatchedFunction mapLuaAddVisibilityCircle;
        PatchedFunction mapLuaAddVisibilityRect;
        // the tolerances' changes ([relationship] set-tolerance, inc-tolerance, load)
        PatchedFunction relationshipSetTolerance;
        PatchedFunction relationshipIncTolerance;
        PatchedFunction relationshipLoad;
        // the player-controlled checks before [relationship] player-hurt-object (calls)
        PatchedFunction relationshipHurtCheckChassisCall;
        PatchedFunction relationshipHurtCheckObjectCall;
        // the talks with npcs ([ui] talk-with-npc-setup, [dialogs] talk-with-npc-close,
        // lua-talk-with-npc-show)
        PatchedFunction npcTalkSetup;
        PatchedFunction npcTalkClose;
        PatchedFunction npcTalkLuaShow;
        // the bar's npc buttons made ([dialogs] npc-list-fill)
        PatchedFunction npcListFill;
        // a vehicle's colour on the HUD ([hooks] target-contour-set-call, radar-vehicle-mark,
        // local-map-player-mark)
        PatchedFunction targetContourSetCall;
        PatchedFunction radarVehicleMark;
        PatchedFunction localMapPlayerMark;
        PatchedFunction localMapDestroyCall;  // the level map's deleting destructor's call of its destructor
        PatchedFunction targetInfoNameColor;
        // the level map's nav points ([hooks] nav-point-add, nav-point-remove)
        PatchedFunction navPointAdd;
        PatchedFunction navPointRemove;
        PatchedFunction mapVisibilityOpenCell;
        PatchedFunction mapInfoRecordPrices;    // RecordTownPrices(ObjectInfo*): a town's prices kept for the map
        PatchedFunction caravanTeamUpdate;      // CaravanTeam::Update: a waiting team removed when the player is far
        PatchedFunction shotMuzzleCall;
        PatchedFunction shotDirectionCall;
        PatchedFunction shotConeCall;
        PatchedFunction shotRayLengthCall;
        // the launchers whose shell flies: their TryShoot, their shots' muzzle and direction calls
        PatchedFunction gunTryShoot;
        PatchedFunction rocketShotMuzzleCall;
        PatchedFunction rocketShotDirectionCall;
        PatchedFunction plasmaShotMuzzleCall;
        PatchedFunction plasmaShotDirectionCall;
        PatchedFunction mortarShotMuzzleCall;
        PatchedFunction mortarShotDirectionCall;
        PatchedFunction mineShotPositionCall;
        PatchedFunction mineShotDirectionCall;
        PatchedFunction collisionPassSpaceCollideCall;  // the collision pass's collide of the physics space
        PatchedFunction nearCallbackCollideCall;        // the near callback's collide of a pair with a space
        PatchedFunction collisionNearCallback;
        // the replies' results in a conversation ([dialogs] run-reply-result)
        PatchedFunction dialogRunReplyResult;
        PatchedFunction dialogPlayerPick;
        // the npc's line in a conversation, the mouse over a reply line ([dialogs] on-npc-line,
        // reply-line-mouse-enter, reply-line-mouse-leave)
        PatchedFunction dialogNpcLine;
        PatchedFunction dialogReplyLineEnter;
        PatchedFunction dialogReplyLineLeave;
        PatchedFunction dialogRepliesKey;  // the replies' list's key down ([dialogs] replies-key-down)
        PatchedFunction dialogsLoadFile;   // a dialogs file's replies into the replies manager
        // a money window's writing of the money ([player-money-window] refresh)
        PatchedFunction playerMoneyWindowRefresh;
        PatchedFunction playerAddMoney;
        // the scripts' message boxes ([ui] msg-manager-show-msg-box)
        PatchedFunction messageBoxShow;
        // the towns' jobs ([dynamic-quests] set-status, create, hunt-finish) and the calls that
        // ask for the player's vehicle for a job (reach, the kill's source, the hunts' count, convoy)
        PatchedFunction dynamicQuestSetStatus;
        PatchedFunction dynamicQuestCreate;
        PatchedFunction dynamicQuestHuntFinish;
        PatchedFunction dynamicQuestReachVehicleCall;
        PatchedFunction dynamicQuestKillSourceCall;
        PatchedFunction dynamicQuestHuntKillCall;
        PatchedFunction dynamicQuestConvoyVehicleCall;
    };

    // The game's renderer plugin (a DLL hta.exe loads before the input plugin): its device
    // wrapper (CDevice) and two of its methods. Addresses are offsets from where the DLL is loaded.
    struct Renderer
    {
        std::string moduleName;                 // e.g. dxrender9.dll
        std::uint32_t deviceOwnerVariable = 0;  // offset in that DLL of its global device wrapper pointer
        std::uint32_t deviceOffset = 0;         // device wrapper -> IDirect3DDevice9*
        PatchedFunction present;                // int __thiscall CDevice::Present()
        PatchedFunction reset;                  // int __thiscall CDevice::Reset()
        PatchedFunction createRenderTexture;    // int* __thiscall CRender::CreateRenderTexture(int* id, int size), ret 0x8
        // device wrapper -> its transform stacks (64 matrices of 16 floats) and the int32 index of
        // each one's top: the view and the projection the game's shaders multiply
        std::uint32_t viewMatrices = 0;
        std::uint32_t viewMatrixIndex = 0;
        std::uint32_t projectionMatrices = 0;
        std::uint32_t projectionMatrixIndex = 0;
    };

    // One object's save and load as the game's save and load do it (ObjectXml): the object's own
    // SaveToXml into the core's XmlFile, dynamic-scene-load-object back.
    struct ObjectXml
    {
        std::uint32_t streamSizeFunction = 0;      // a stream: int Size()
        std::uint32_t streamReadFunction = 0;      // int Read(void* buffer, int size)
        std::uint32_t streamWriteFunction = 0;     // void Write(const void* buffer, int size)
        std::uintptr_t objectLoadFromXml = 0;      // int __thiscall Obj::LoadFromXml(XmlFile*, const XmlNode*): the base load
        std::string nameAttribute;                 // the attribute of the object's name ("Name")
    };

    // The game's input plugin (input_di8_orig.dll behind EngineProtocol's loader): methods of its
    // input object. Addresses are offsets from where the DLL is loaded.
    struct Input
    {
        std::string moduleName;   // e.g. input_di8_orig.dll
        PatchedFunction update;   // void __thiscall Update()
        PatchedFunction getAxis;  // int __thiscall GetAxis(int index)
        // void __thiscall AddKeyboardEvent(const KeyboardEvent* event), ret 0x4, and the event
        PatchedFunction addKeyboardEvent;
        std::uint32_t keyboardEventSize = 0;
        std::uint32_t keyboardEventKey = 0;      // uint16: the DIK code | the modifier bits
        std::uint32_t keyboardEventShift = 0;    // the modifier bit of a Shift key held
        std::uint32_t keyboardEventPressed = 0;  // int32: nonzero down
    };

    // [library]: the community builds' library.dll, its C runtime's table of open files (blocks of
    // entries: a CRITICAL_SECTION its writes hold and the file's HANDLE). Offsets from where the DLL
    // is loaded.
    struct Library
    {
        std::string moduleName;  // library.dll
        std::uint32_t fileTable = 0;          // pointers to the blocks (null: not made)
        std::uint32_t fileTableBlocks = 0;
        std::uint32_t fileBlockEntries = 0;
        std::uint32_t fileEntrySize = 0;
        std::uint32_t fileEntryLock = 0;      // CRITICAL_SECTION
        std::uint32_t fileEntryHandle = 0;    // HANDLE
    };

    std::filesystem::path sourceFile;
    std::string name;
    // [memory] library-log: the community builds' library.dll log in the working directory
    // (UnavoidableCommunityPatchInjection); empty in a build without it
    std::string libraryLog;
    std::optional<Library> library;  // nothing: no [library] section (or it is incomplete)
    // the other done files that match the running executable as well (ReadForRunningGame uses the
    // first): their code signatures do not tell the builds apart
    std::vector<std::string> alsoMatching;
    bool done = false;  // the header's done: a file still being filled is never used
    std::vector<CodeSignature> signatures;
    // The engine types' functions and globals in this build (EngineTypes::addressEntries' order); SetCurrent puts them
    // into EngineTypes::addresses.
    std::vector<std::uintptr_t> engineTypeAddresses;
    // A byte change for test copies ([test-patches]).
    struct TestPatch : BytePatch
    {
        std::string name;
    };
    std::vector<TestPatch> testPatches;
    LuaApi lua;
    LuaThreads luaThreads;
    ObjectTable objects;
    Weather weather;
    Profiles profiles;
    UserInterface userInterface;
    Sound sound;
    Application application;
    TargetInfo targetInfo;
    StaticAutoGun staticAutoGun;
    Player player;
    InfectionZones infectionZones;
    CinemaPanel cinemaPanel;
    VehiclePhysics vehiclePhysics;
    LuaArguments luaArguments;
    GameImpulse gameImpulse;
    Files files;
    Stackwalker stackwalker;
    WorldCells worldCells;
    PhysicObject physicObject;
    VehicleParts vehicleParts;
    DummyObject dummyObject;
    Town town;
    TownDialog townDialog;
    Workshop workshop;
    Inventory inventory;
    Quests quests;
    DynamicQuests dynamicQuests;
    Story story;
    Storages storages;
    NpcTalk npcTalk;
    HudColors hudColors;
    ItemInfo itemInfo;
    NavPoints navPoints;
    CaravanTeam caravanTeam;
    Shots shots;
    UiStrings uiStrings;
    Cinematic cinematic;
    CinemaLines cinemaLines;
    Location location;
    EngineProtocolLayouts layouts{};
    Hooks hooks;
    std::optional<Renderer> renderer;  // nothing: no [renderer] section (or it is incomplete)
    std::string rendererProblem;       // why there is no renderer
    ObjectXml objectXml;
    std::optional<Input> input;        // nothing: no [input] section (or it is incomplete)
    std::string inputProblem;          // why there is no input

    // The data for the running executable from the files in engineDirectory, or nothing (and
    // why, for every file tried, in errorMessage).
    static std::optional<Protocol> ReadForRunningGame(const std::filesystem::path& engineDirectory,
                                                      std::string& errorMessage);

    // Reads one file (without checking it against memory).
    static std::optional<Protocol> ReadFile(const std::filesystem::path& filePath, std::string& errorMessage);

    // True when every code signature matches the running executable; otherwise the first
    // mismatch is described in errorMessage.
    bool MatchesRunningGame(std::string& errorMessage) const;

    // The data the running EngineProtocol uses (after ReadForRunningGame succeeded).
    static const Protocol& Get() { return *current; }
    // The data EngineProtocol uses from now on; its engine types' addresses too.
    static void SetCurrent(const Protocol* data);

private:
    static inline const Protocol* current = nullptr;
};
