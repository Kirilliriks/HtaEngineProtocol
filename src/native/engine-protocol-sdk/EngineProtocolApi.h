/* EngineProtocolApi.h
 *
 * The only contract between engine-protocol.dll and its extensions (data\extensions\*.dll): plain C
 * structs and function pointers, so an extension built with another compiler still loads. C++
 * extensions use the SDK on top of it (EngineProtocol.h, EngineListener, EngineVehicle, ...).
 *
 * An extension exports three functions (the SDK's ENGINE_PROTOCOL_EXTENSION macro writes them):
 *
 *     EngineProtocolExtensionGetInfo()           what it is and which API version it was built for
 *     EngineProtocolExtensionStart(api, self)    registers its listeners; 0 refuses (it is unloaded)
 *     EngineProtocolExtensionStop()              before EngineProtocol unloads it
 *
 * Versioning: an extension built for major.minor loads when the major is the same and the minor
 * is at most the running one. New members are only ever appended to the structs below; size
 * tells which exist. An extension built with the C++ SDK has one more condition: the SDK compiles
 * the engine types in (field offsets, constants, function table offsets), so it starts only when
 * their layout checksum is the running engine-protocol.dll's (engineTypesHash). Any change of that
 * layout - a field, constant or function table method added to or moved in schema.toml, a class's
 * base - changes the checksum, and such an extension must be built again with the new SDK, whatever
 * the minor version. A plain C extension that uses only these structs is not checked.
 *
 * Every function here is called on the game's main thread unless its comment says otherwise.
 * Listeners run on the thread the engine raises the event on (the main thread for everything
 * the game's Lua does).
 */

#ifndef ENGINE_PROTOCOL_API_H
#define ENGINE_PROTOCOL_API_H

#include <stdint.h>
#include <wchar.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ENGINE_PROTOCOL_CALL __cdecl
#define ENGINE_PROTOCOL_API_VERSION_MAJOR 1
#define ENGINE_PROTOCOL_API_VERSION_MINOR 57

/* ---- events -------------------------------------------------------------------------------- */

typedef int32_t EngineProtocolEventType;
enum
{
    EngineProtocolEvent_Frame = 0,                  /* EngineProtocolFrameEvent */
    EngineProtocolEvent_LevelLoaded = 1,            /* EngineProtocolLevelLoadedEvent */
    EngineProtocolEvent_LevelTick = 2,              /* EngineProtocolLevelTickEvent */
    EngineProtocolEvent_ObjectCreating = 3,         /* EngineProtocolObjectCreatingEvent, can block */
    EngineProtocolEvent_ObjectCreated = 4,          /* EngineProtocolObjectCreatedEvent */
    EngineProtocolEvent_VehicleSpawned = 5,         /* EngineProtocolVehicleSpawnedEvent */
    EngineProtocolEvent_VehicleRemoved = 6,         /* EngineProtocolVehicleRemovedEvent */
    EngineProtocolEvent_VehicleDestination = 7,     /* EngineProtocolVehicleDestinationEvent, can block */
    EngineProtocolEvent_GunTarget = 8,              /* EngineProtocolGunTargetEvent */
    EngineProtocolEvent_TeamDecisionStep = 9,       /* EngineProtocolTeamDecisionStepEvent, can block */
    EngineProtocolEvent_TriggerScript = 10,         /* EngineProtocolTriggerScriptEvent, can block */
    EngineProtocolEvent_TriggerScriptFinished = 11, /* EngineProtocolTriggerScriptFinishedEvent */
    EngineProtocolEvent_WandererSpawn = 12,         /* EngineProtocolWandererSpawnEvent, can block */
    EngineProtocolEvent_RenderPresent = 13,         /* EngineProtocolRenderPresentEvent */
    EngineProtocolEvent_RenderReset = 14,           /* EngineProtocolRenderResetEvent */
    EngineProtocolEvent_WindowCreated = 15,         /* EngineProtocolWindowCreatedEvent (since API 1.3) */
    EngineProtocolEvent_WindowCommand = 16,         /* EngineProtocolWindowCommandEvent, can block (since API 1.3) */
    EngineProtocolEvent_GameSaving = 17,            /* EngineProtocolGameSavingEvent (since API 1.3) */
    EngineProtocolEvent_GameSaved = 18,             /* EngineProtocolGameSavedEvent (since API 1.3) */
    EngineProtocolEvent_GameLoading = 19,           /* EngineProtocolGameLoadingEvent (since API 1.3) */
    EngineProtocolEvent_VehicleHeadlights = 20,     /* EngineProtocolVehicleHeadlightsEvent, can block (since API 1.3) */
    EngineProtocolEvent_VehicleHorn = 21,           /* EngineProtocolVehicleHornEvent, can block (since API 1.3) */
    EngineProtocolEvent_VehicleAimStarted = 22,     /* EngineProtocolVehicleAimEvent (since API 1.3) */
    EngineProtocolEvent_VehicleAimStopped = 23,     /* EngineProtocolVehicleAimEvent (since API 1.3) */
    EngineProtocolEvent_PlayerVehicleDestroyed = 24, /* EngineProtocolPlayerVehicleDestroyedEvent, can block (since API 1.3) */
    EngineProtocolEvent_BreakableObjectState = 25,  /* EngineProtocolBreakableObjectStateEvent, can block (since API 1.3) */
    EngineProtocolEvent_ObjectRemoved = 26,         /* EngineProtocolObjectRemovedEvent (since API 1.3) */
    EngineProtocolEvent_MouseInput = 27,            /* EngineProtocolMouseInputEvent, can block (since API 1.3) */
    EngineProtocolEvent_RadarChanged = 28,          /* EngineProtocolRadarChangedEvent (since API 1.3) */
    EngineProtocolEvent_VehicleDamage = 29,         /* EngineProtocolVehicleDamageEvent, can block (since API 1.3) */
    EngineProtocolEvent_KeyboardInput = 30,         /* EngineProtocolKeyboardInputEvent, can block (since API 1.3) */
    EngineProtocolEvent_VehicleDropChest = 31,      /* EngineProtocolVehicleDropChestEvent, can block (since API 1.3) */
    EngineProtocolEvent_RepositoryOverflow = 32,    /* EngineProtocolRepositoryOverflowEvent (since API 1.3) */
    EngineProtocolEvent_PlayerTakeChests = 33,      /* EngineProtocolPlayerTakeChestsEvent, can block (since API 1.3) */
    EngineProtocolEvent_InventoryWindow = 34,       /* EngineProtocolInventoryWindowEvent (since API 1.3) */
    EngineProtocolEvent_TownGate = 35,              /* EngineProtocolTownGateEvent, can block (since API 1.3) */
    EngineProtocolEvent_TownEntering = 36,          /* EngineProtocolTownEnteringEvent, can block (since API 1.3) */
    EngineProtocolEvent_TownEntered = 37,           /* EngineProtocolTownEnteredEvent (since API 1.3) */
    EngineProtocolEvent_TownLeaving = 38,           /* EngineProtocolTownLeavingEvent (since API 1.3) */
    EngineProtocolEvent_VehicleCustomControl = 39,  /* EngineProtocolVehicleCustomControlEvent, can block (since API 1.3) */
    EngineProtocolEvent_WorkshopService = 40,       /* EngineProtocolWorkshopServiceEvent (since API 1.3) */
    EngineProtocolEvent_WorkshopTrade = 41,         /* EngineProtocolWorkshopTradeEvent (since API 1.3) */
    EngineProtocolEvent_ItemDragged = 42,           /* EngineProtocolItemDraggedEvent (since API 1.3) */
    EngineProtocolEvent_VehicleAppearance = 43,     /* EngineProtocolVehicleAppearanceEvent (since API 1.3) */
    EngineProtocolEvent_WeatherApplied = 44,        /* EngineProtocolWeatherAppliedEvent (since API 1.3) */
    EngineProtocolEvent_GameTimeChanged = 45,       /* EngineProtocolGameTimeChangedEvent (since API 1.3) */
    EngineProtocolEvent_PhysicsObjectMoved = 46,    /* EngineProtocolPhysicsObjectMovedEvent (since API 1.3) */
    EngineProtocolEvent_VehiclePartLost = 47,       /* EngineProtocolVehiclePartLostEvent (since API 1.3) */
    EngineProtocolEvent_ObjectRepositoryChanged = 48, /* EngineProtocolObjectRepositoryChangedEvent (since API 1.3) */
    EngineProtocolEvent_QuestStateChanged = 49,     /* EngineProtocolQuestStateChangedEvent (since API 1.3) */
    EngineProtocolEvent_QuestChange = 50,           /* EngineProtocolQuestChangeEvent, can block (since API 1.3) */
    EngineProtocolEvent_QuestScript = 51,           /* EngineProtocolQuestScriptEvent, can block (since API 1.3) */
    EngineProtocolEvent_QuestItemChange = 52,       /* EngineProtocolQuestItemChangeEvent, can block (since API 1.3) */
    EngineProtocolEvent_NpcSpokenCountChanged = 53, /* EngineProtocolNpcSpokenCountChangedEvent (since API 1.3) */
    EngineProtocolEvent_TriggerVariableChanged = 54, /* EngineProtocolTriggerVariableChangedEvent (since API 1.3) */
    EngineProtocolEvent_MapKnowledgeAdded = 55,     /* EngineProtocolMapKnowledgeAddedEvent (since API 1.3) */
    EngineProtocolEvent_JournalEntry = 56,          /* EngineProtocolJournalEntryEvent, can block (since API 1.3) */
    EngineProtocolEvent_GunReload = 57,             /* EngineProtocolGunReloadEvent (since API 1.3) */
    EngineProtocolEvent_ToleranceChange = 58,       /* EngineProtocolToleranceChangeEvent, can block (since API 1.3) */
    EngineProtocolEvent_NpcTalkStart = 59,          /* EngineProtocolNpcTalkStartEvent, can block (since API 1.3) */
    EngineProtocolEvent_NpcTalkEnd = 60,            /* EngineProtocolNpcTalkEndEvent (since API 1.3) */
    EngineProtocolEvent_DialogReply = 61,           /* EngineProtocolDialogReplyEvent, can block (since API 1.3) */
    EngineProtocolEvent_VehiclePartHealthChanged = 62, /* EngineProtocolVehiclePartHealthChangedEvent (since API 1.3) */
    EngineProtocolEvent_DialogPick = 63,            /* EngineProtocolDialogPickEvent, can block (since API 1.3) */
    EngineProtocolEvent_PlayerMoneyChange = 64,     /* EngineProtocolPlayerMoneyChangeEvent, can block (since API 1.3) */
    EngineProtocolEvent_MessageBox = 65,            /* EngineProtocolMessageBoxEvent, can block (since API 1.3) */
    EngineProtocolEvent_DynamicQuestStatus = 66,    /* EngineProtocolDynamicQuestStatusEvent, can block (since API 1.3) */
    EngineProtocolEvent_DynamicQuestCreate = 67,    /* EngineProtocolDynamicQuestCreateEvent, can block (since API 1.3) */
    EngineProtocolEvent_DynamicQuestFinish = 68,    /* EngineProtocolDynamicQuestFinishEvent, can block (since API 1.3) */
    EngineProtocolEvent_Cinematic = 69,             /* EngineProtocolCinematicEvent, stage SkipAsked can block (since API 1.3) */
    EngineProtocolEvent_TradeWindow = 71,           /* EngineProtocolTradeWindowEvent (since API 1.3) */
    EngineProtocolEvent_WindowShown = 72,           /* EngineProtocolWindowShownEvent (since API 1.3) */
    EngineProtocolEvent_WindowHidden = 73,          /* EngineProtocolWindowHiddenEvent (since API 1.3) */
    EngineProtocolEvent_DialogMessageChanged = 74,  /* EngineProtocolDialogMessageChangedEvent (since API 1.3) */
    EngineProtocolEvent_DialogReplyHover = 75,      /* EngineProtocolDialogReplyHoverEvent, can block (since API 1.3) */
    EngineProtocolEvent_MoneyWindowRefreshed = 76,  /* EngineProtocolMoneyWindowRefreshedEvent (since API 1.3) */
    EngineProtocolEvent_DialogReplyKey = 77,        /* EngineProtocolDialogReplyKeyEvent, can block (since API 1.3) */
    EngineProtocolEvent_TownLeaveAsked = 78,        /* EngineProtocolTownLeaveAskedEvent, can block (since API 1.3) */
    EngineProtocolEvent_VehicleGhostRemoved = 79,   /* EngineProtocolVehicleGhostRemovedEvent (since API 1.3) */
    EngineProtocolEvent_RadioFirstSee = 80,         /* EngineProtocolRadioFirstSeeEvent, can block (since API 1.3) */
    EngineProtocolEvent_PassToMap = 81,             /* EngineProtocolPassToMapEvent, can block (since API 1.3) */
    EngineProtocolEvent_WindowToFront = 82,         /* EngineProtocolWindowToFrontEvent (since API 1.3) */
    EngineProtocolEvent_SaveGameRequest = 83,       /* EngineProtocolSaveGameRequestEvent, can block (since API 1.3) */
    EngineProtocolEvent_LoadGameRequest = 84,       /* EngineProtocolLoadGameRequestEvent, can block (since API 1.3) */
    EngineProtocolEvent_GunFiringStarted = 85,      /* EngineProtocolGunFiringStartedEvent (since API 1.3) */
    EngineProtocolEvent_VehicleAiFire = 86,         /* EngineProtocolVehicleAiFireEvent, can block (since API 1.3) */
    EngineProtocolEvent_ScriptObjectPlaced = 87,    /* EngineProtocolScriptObjectPlacedEvent (since API 1.3) */
    EngineProtocolEvent_GunFireOrder = 88,          /* EngineProtocolGunFireOrderEvent (since API 1.3) */
    EngineProtocolEvent_ApplicationFocus = 89,      /* EngineProtocolApplicationFocusEvent (since API 1.3) */
    EngineProtocolEvent_InfectionZoneUpdate = 90,   /* EngineProtocolInfectionZoneUpdateEvent, can block (since API 1.3) */
    EngineProtocolEvent_GamePause = 91,             /* EngineProtocolGamePauseEvent (since API 1.3) */
    EngineProtocolEvent_UserNavPoint = 92,          /* EngineProtocolUserNavPointEvent (since API 1.3) */
    EngineProtocolEvent_MotherPanelPage = 93,       /* EngineProtocolMotherPanelPageEvent (since API 1.3) */
    EngineProtocolEvent_MapCellOpened = 94,         /* EngineProtocolMapCellOpenedEvent (since API 1.3) */
    EngineProtocolEvent_BarricadeRoll = 95,         /* EngineProtocolBarricadeRollEvent, can block (since API 1.3) */
    EngineProtocolEvent_StaticAutoGunDamage = 96,   /* EngineProtocolStaticAutoGunDamageEvent, can block (since API 1.3) */
    EngineProtocolEvent_StaticAutoGunDestroyed = 97, /* EngineProtocolStaticAutoGunDestroyedEvent (since API 1.3) */
    EngineProtocolEvent_GunShot = 98,               /* EngineProtocolGunShotEvent (since API 1.3) */
    EngineProtocolEvent_VehicleDamaged = 99,        /* EngineProtocolVehicleDamagedEvent (since API 1.3) */
    EngineProtocolEvent_VehicleWheelBroken = 100,   /* EngineProtocolVehicleWheelBrokenEvent, can block (since API 1.3) */
    EngineProtocolEvent_GunShotResolved = 101,      /* EngineProtocolGunShotResolvedEvent (since API 1.3) */
    EngineProtocolEvent_VehicleHealthLost = 102,    /* EngineProtocolVehicleHealthLostEvent (since API 1.3) */
    EngineProtocolEvent_SettlementVehicleSpawn = 103,  /* EngineProtocolSettlementVehicleSpawnEvent, can block (since API 1.17) */
    EngineProtocolEvent_VehicleGetUnstuckAsked = 104,  /* EngineProtocolVehicleGetUnstuckAskedEvent, can block (since API 1.18) */
    EngineProtocolEvent_TownPricesRecorded = 105,      /* EngineProtocolTownPricesRecordedEvent (since API 1.23) */
    EngineProtocolEvent_HudCounter = 106,              /* EngineProtocolHudCounterEvent (since API 1.29) */
    EngineProtocolEvent_HelpShow = 107,                /* EngineProtocolHelpShowEvent, can block (since API 1.29) */
    EngineProtocolEvent_ItemInfoFilled = 108,          /* EngineProtocolItemInfoFilledEvent (since API 1.29) */
    EngineProtocolEvent_ItemSlotHighlight = 109,       /* EngineProtocolItemSlotHighlightEvent (since API 1.29) */
    EngineProtocolEvent_RepositoryItemsChange = 110,   /* EngineProtocolRepositoryItemsChangeEvent, can block (since API 1.32) */
    EngineProtocolEvent_TriggerActivation = 111,       /* EngineProtocolTriggerActivationEvent, can block (since API 1.38) */
    EngineProtocolEvent_ScriptCinematic = 112,         /* EngineProtocolScriptCinematicEvent, can block (since API 1.38) */
    EngineProtocolEvent_ObjectParentChanged = 113,     /* EngineProtocolObjectParentChangedEvent (since API 1.43) */
    EngineProtocolEvent_TownArticleChanged = 114,      /* EngineProtocolTownArticleChangedEvent (since API 1.43) */
    EngineProtocolEvent_VehicleModifierDropped = 115,  /* EngineProtocolVehicleModifierDroppedEvent (since API 1.46) */
    EngineProtocolEvent_BossUpdate = 116,              /* EngineProtocolBossUpdateEvent, can block (since API 1.50) */
    EngineProtocolEvent_BossDamage = 117,              /* EngineProtocolBossDamageEvent, can block (since API 1.50) */
    EngineProtocolEvent_BossAction = 118,              /* EngineProtocolBossActionEvent (since API 1.51) */
    EngineProtocolEvent_BossExplosion = 119,           /* EngineProtocolBossExplosionEvent (since API 1.51) */
    EngineProtocolEvent_BossArmTurn = 120,             /* EngineProtocolBossArmTurnEvent (since API 1.52) */
    EngineProtocolEvent_BossProgress = 121,            /* EngineProtocolBossProgressEvent (since API 1.53) */
    EngineProtocolEvent_BossArmHold = 122,             /* EngineProtocolBossArmHoldEvent (since API 1.55) */
    EngineProtocolEvent_VehicleContact = 123,          /* EngineProtocolVehicleContactEvent (since API 1.56) */
    EngineProtocolEvent_Count = 124
};

/* What a listener answers. The first Block ends the dispatch; events that cannot block ignore it. */
typedef int32_t EngineProtocolEventResult;
enum
{
    EngineProtocolEventResult_Continue = 0,
    EngineProtocolEventResult_Block = 1
};

/* Application: the start of every frame (the window messages are pumped next), menus too. */
typedef struct EngineProtocolFrameEvent
{
    uint32_t frameNumber;
} EngineProtocolFrameEvent;

/* Server: the game's server was set up for a level (Server::Init, data\scripts\server.lua ran).
 * The old level's objects are gone; the new level's map and objects are loaded next. */
typedef struct EngineProtocolLevelLoadedEvent
{
    uint32_t levelNumber;
    const char* levelName;  /* the level's name (what Lua GetLevelName returns); never null */
} EngineProtocolLevelLoadedEvent;

/* ObjectContainer: the level's objects were updated (ObjContainer::Update): every frame while a
 * level runs, with the game time it advanced (0 while paused); also 3 times 0.01 s when a level
 * has been loaded. Not in menus or while loading. */
typedef struct EngineProtocolLevelTickEvent
{
    uint32_t tickNumber;
    float deltaTime;  /* seconds of game time, as the objects and the triggers' timers count it */
} EngineProtocolLevelTickEvent;

/* ObjectContainer: CreateNewObject is about to create an object (map loading, scripts, the
 * engine). Block: it is not created and CreateNewObject returns resultObjectId (-1 = "not
 * created", which scripts check; or the id of an existing object to hand out instead). */
typedef struct EngineProtocolObjectCreatingEvent
{
    int32_t prototypeId;
    const char* objectName;  /* may be empty, never null */
    int32_t parentId;
    int32_t belong;
    int32_t fromScript;      /* nonzero: a script's g_ObjCont:CreateNewObject */
    int32_t resultObjectId;  /* in/out, -1 */
} EngineProtocolObjectCreatingEvent;

typedef int32_t EngineProtocolObjectSource;
enum
{
    EngineProtocolObjectSource_Created = 0,     /* CreateNewObject */
    EngineProtocolObjectSource_Registered = 1   /* RegisterObjectWithId (a loaded saved game) */
};

/* ObjectContainer: an object was created (with its parts; its creator may still set it up:
 * position, side, team). Raised once per object, inside the engine's creation. */
typedef struct EngineProtocolObjectCreatedEvent
{
    int32_t objectId;
    EngineProtocolObjectSource source;
    int32_t prototypeId;     /* -1 for Registered */
    const char* objectName;  /* empty for Registered */
    int32_t fromScript;
    /* nonzero: the interface made it for a window, not for the world (since API 1.3) - a town
     * workshop's "VehicleToSell" (the truck a cabin / basket swap or a truck deal shows) or an
     * object view's "TempObj"; the window deletes it again */
    int32_t interfaceObject;
} EngineProtocolObjectCreatedEvent;

/* ObjectContainer: the object just created (ObjectCreated, raised before) is a vehicle. */
typedef struct EngineProtocolVehicleSpawnedEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t interfaceObject;  /* as ObjectCreatedEvent's (since API 1.3) */
} EngineProtocolVehicleSpawnedEvent;

/* ObjectContainer: a vehicle leaves the object table (deleted, or kept alive by a level unload);
 * raised while it still exists, its id is not valid afterwards. */
typedef struct EngineProtocolVehicleRemovedEvent
{
    int32_t objectId;
} EngineProtocolVehicleRemovedEvent;

/* Vehicle::SetDestination: the AI orders the vehicle to drive to a point. Block drops the order. */
typedef struct EngineProtocolVehicleDestinationEvent
{
    int32_t objectId;
    void* vehicle;
    const float* destination;  /* x, y, z */
} EngineProtocolVehicleDestinationEvent;

/* Gun::SetTarget: a gun is aimed at a point (the player's, the AI's, custom control). */
typedef struct EngineProtocolGunTargetEvent
{
    int32_t objectId;
    void* gun;
    float x;
    float y;
    float z;
} EngineProtocolGunTargetEvent;

/* Team: one step of a team's AI (teammain.lua's decision matrix). Block skips it. */
typedef struct EngineProtocolTeamDecisionStepEvent
{
    int32_t teamObjectId;
    void* team;
} EngineProtocolTeamDecisionStepEvent;

/* Trigger::Update of a fired trigger: it is about to run its Lua script. Block: it goes back to
 * waiting as if it had run. Always followed by TriggerScriptFinished on the same thread. */
typedef struct EngineProtocolTriggerScriptEvent
{
    int32_t triggerObjectId;
    void* trigger;
    const char* triggerName;
    /* the object that fired it (since API 1.3): the first one its game events noted since its last
     * run - the one that entered its location (GE_OBJECT_ENTERS_LOCATION / LEAVES), or the object
     * of an object's event (e.g. GE_OBJECT_DIE); -1: none (a time period, a cinematic's event) */
    int32_t eventObjectId;
    /* the id of the game event that fired it (since API 1.38; its triggers.xml eventid, e.g. 57 GE_END_CINEMATIC, see
     * [trigger] in the engine data): the last one the trigger noted - one fired by EngineTrigger::Fire keeps the
     * event before; -1: not known */
    int32_t eventId;
    /* nonzero (since API 1.38): no fire, the script paused under this number goes on from its message box
     * (ResumeScript); it cannot be blocked */
    int32_t resumedScript;
} EngineProtocolTriggerScriptEvent;

/* Trigger::Activate or Deactivate is about to change a trigger (since API 1.38): the Lua methods trigger:Activate /
 * Deactivate (server.lua TActivate / TDeactivate, so mostly a script's), and Activate for each trigger at a level's
 * start. Block: the trigger stays as it is (its state and what its events are subscribed to). */
typedef struct EngineProtocolTriggerActivationEvent
{
    int32_t triggerObjectId;
    void* trigger;
    const char* triggerName;
    int32_t active;  /* nonzero: Activate (it waits for its events), zero: Deactivate */
} EngineProtocolTriggerActivationEvent;

typedef struct EngineProtocolTriggerScriptFinishedEvent
{
    int32_t triggerObjectId;
    void* trigger;
    const char* triggerName;
    int32_t ran;      /* nonzero: the script ran (zero: no script, or not updated yet) */
    int32_t blocked;  /* nonzero: a listener blocked it */
    /* nonzero (since API 1.38): the script paused at a message box under this number (MessageBoxEvent's result
     * EngineProtocolMessageBoxResult_Pause) and has not ended: ResumeScript or DropScript */
    int32_t pausedScript;
} EngineProtocolTriggerScriptFinishedEvent;

/* WanderersManager: a caravan or vagabond team is about to spawn. Block skips it. */
typedef struct EngineProtocolWandererSpawnEvent
{
    void* manager;
} EngineProtocolWandererSpawnEvent;

/* Settlement: a settlement (a town for a convoy job's caravan, a lair) is about to spawn a truck. Block
 * spawns none: the game goes on as when no place is free. (since API 1.17) */
typedef struct EngineProtocolSettlementVehicleSpawnEvent
{
    void* settlement;
} EngineProtocolSettlementVehicleSpawnEvent;

/* Vehicle: the player's key asks the game to get its truck unstuck. Block: the game does nothing. (since API 1.18) */
typedef struct EngineProtocolVehicleGetUnstuckAskedEvent
{
    int32_t objectId;
} EngineProtocolVehicleGetUnstuckAskedEvent;

/* A town's prices as the level map keeps them (since API 1.23): a prototype's, what the player pays for one
 * there (buy) and gets for one (sell); below 0 when the town does not trade it. */
typedef struct EngineProtocolTownPrice
{
    int32_t prototypeId;
    float buy;
    float sell;
} EngineProtocolTownPrice;

/* The game kept a town's prices for its level map (the player left the town: the map shows them away from it,
 * and the game saves them). The prices are valid during the dispatch only. (since API 1.23) */
typedef struct EngineProtocolTownPricesRecordedEvent
{
    const char* levelName;
    const char* townName;
    const EngineProtocolTownPrice* prices;
    int32_t count;
} EngineProtocolTownPricesRecordedEvent;

/* UserInterface (since API 1.29): the HUD refreshed its countdown of a timed quest (IW_WND_COUNTER): it is the HUD's
 * child while a hunt is taken, taken out of it without one. The game shows and hides it so, not by the UI manager's
 * Show and Hide (no WindowShownEvent / WindowHiddenEvent). Raised after the refresh, also when nothing changed. */
typedef struct EngineProtocolHudCounterEvent
{
    int32_t shown;  /* nonzero: the countdown is the HUD's child (on the screen with it) */
    void* counter;  /* the CounterWnd */
} EngineProtocolHudCounterEvent;

/* UserInterface (since API 1.29): the game is about to show a help window - from a script (Lua HelpManager:ShowHelp),
 * the help key, or its auto help the first time a window opens while the profile has auto help on. A help window is
 * a modal: the game's modal loop runs until the player closes it. Block: none is shown (the profile does not count
 * it as shown either). */
typedef struct EngineProtocolHelpShowEvent
{
    const char* helpId;  /* the help id's name (data\if\strings\help.xml, e.g. "HELP_ID_TALK_WITH_NPC") */
} EngineProtocolHelpShowEvent;

/* UserInterface (since API 1.29): an item tooltip (ItemInfoWnd: the game's own, the UI manager's window layouts
 * itemInfoWindowId, or one made from a layout) has its lines for its item: made anew (an item shown) or their texts
 * replaced (the item or the money changed). Raised after it. */
typedef struct EngineProtocolItemInfoFilledEvent
{
    void* window;  /* the ItemInfoWnd */
} EngineProtocolItemInfoFilledEvent;

/* UserInterface (since API 1.29): an item slot (VehiclePartWnd, GadgetWnd, RepositoryItemWnd) answered the item
 * under the mouse: the game tells every window of each item the mouse comes onto (a repository's cell, another slot)
 * and of its leaving. highlighted: the slot takes that item and is drawn highlighted (its state layouts
 * itemSlotStateSuitable, its frame the pane layouts itemSlotHighlightPane names); zero: the mouse left the item, or
 * the slot does not take it. Raised after the slot's answer, for every slot. */
typedef struct EngineProtocolItemSlotHighlightEvent
{
    void* slot;           /* the item slot */
    int32_t highlighted;  /* nonzero: highlighted */
} EngineProtocolItemSlotHighlightEvent;

/* The lines of an item tooltip by what they tell (GetItemInfoLine); Other: any other line (a type, a warning). */
typedef enum EngineProtocolItemInfoLine
{
    EngineProtocolItemInfoLine_Other = 0,
    EngineProtocolItemInfoLine_Name = 1,            /* the item's name */
    EngineProtocolItemInfoLine_Amount = 2,          /* a stack's count */
    EngineProtocolItemInfoLine_Armor = 3,           /* a vehicle part's health: "current/maximum" */
    EngineProtocolItemInfoLine_Durability = 4,      /* "current/maximum" */
    EngineProtocolItemInfoLine_MaxSpeed = 5,
    EngineProtocolItemInfoLine_Torque = 6,
    EngineProtocolItemInfoLine_EnginePower = 7,
    EngineProtocolItemInfoLine_Damage = 8,          /* a gun's damage (and its damage type) */
    EngineProtocolItemInfoLine_FiringRate = 9,      /* shots a minute */
    EngineProtocolItemInfoLine_FiringRange = 10,    /* metres */
    EngineProtocolItemInfoLine_Price = 11,
    EngineProtocolItemInfoLine_Resistance = 12,
    EngineProtocolItemInfoLine_ShellPool = 13,      /* "current/maximum" */
    EngineProtocolItemInfoLine_ChargeSize = 14,     /* "current/maximum" */
    EngineProtocolItemInfoLine_RechargingTime = 15, /* seconds */
    EngineProtocolItemInfoLine_BasketCapacity = 16,
    EngineProtocolItemInfoLine_Accuracy = 17,       /* percent */
    EngineProtocolItemInfoLine_Count = 18
} EngineProtocolItemInfoLine;

/* Renderer: the finished frame is about to be shown (IDirect3DDevice9* of the renderer). */
typedef struct EngineProtocolRenderPresentEvent
{
    void* device;
} EngineProtocolRenderPresentEvent;

typedef int32_t EngineProtocolRenderResetPhase;
enum
{
    EngineProtocolRenderReset_Before = 0,  /* release video memory resources */
    EngineProtocolRenderReset_After = 1    /* result nonzero: recreate them */
};

/* Renderer: the device is reset (video memory resources are lost), raised before and after. */
typedef struct EngineProtocolRenderResetEvent
{
    void* device;
    EngineProtocolRenderResetPhase phase;
    int32_t result;
} EngineProtocolRenderResetEvent;

/* UserInterface (since API 1.3): the UI manager created one of its windows (an item of
 * data\if\dialogs\uiwindows.xml: AT_APP_START ones such as the main menu when the game starts,
 * a level's when it loads) from its layout file, set it up and registered it under its id. The
 * place to add children to it (AddUiChildWindow) or move them. */
typedef struct EngineProtocolWindowCreatedEvent
{
    void* window;            /* the window (Wnd or a subclass) */
    int32_t windowId;        /* its id in the UI manager (IW_* of uiwindows.xml, see GetUiWindowId) */
    const char* className;   /* e.g. "MainMenuUI"; never null */
    const char* layoutFile;  /* e.g. "data\if\dialogs\mainmenuwnd.xml"; never null */
} EngineProtocolWindowCreatedEvent;

/* UserInterface (since API 1.3): the engine made a window its parent's first child, which is drawn
 * over its siblings (Obj::MoveChildToFront): a window shown, a cutscene's panel, the game's HUD
 * switched on - also where no WindowShownEvent comes. Not raised for MoveUiChildWindowToFront (an
 * extension's own move). A window that must stay over the others moves itself to the front again
 * (MoveUiChildWindowToFront on its parent). */
typedef enum EngineProtocolProfileRename
{
    EngineProtocolProfileRename_Done = 0,
    EngineProtocolProfileRename_Failed = 1,   /* no profile in use, or its folder could not be moved */
    EngineProtocolProfileRename_Empty = 2,
    EngineProtocolProfileRename_Invalid = 3,  /* it ends with a space or has a symbol the game refuses */
    EngineProtocolProfileRename_Exists = 4
} EngineProtocolProfileRename;

typedef struct EngineProtocolWindowToFrontEvent
{
    void* parent;
    void* window;
} EngineProtocolWindowToFrontEvent;

/* UserInterface (since API 1.3): a top window was shown (the UI manager's base Show: it became a
 * child of the root window), e.g. a cutscene's CinematicPanel. Raised after it is shown, so a
 * listener may move another shown window over it (MoveUiChildWindowToFront on its parent). */
typedef struct EngineProtocolWindowShownEvent
{
    int32_t windowId;  /* its id in the UI manager (IW_* of uiwindows.xml, see GetUiWindowId) */
} EngineProtocolWindowShownEvent;

/* UserInterface (since API 1.3): a top window was hidden (the UI manager's base Hide: a window
 * closing itself, the manager's set-visible, the game's mode changing). Raised after it. */
typedef struct EngineProtocolWindowHiddenEvent
{
    int32_t windowId;  /* its id in the UI manager */
} EngineProtocolWindowHiddenEvent;

/* UserInterface (since API 1.3): a window sends a command to its parent (a button was clicked,
 * a list's selection changed, ...), before the parent handles it. Block: the parent does not
 * get it (the listener handled it). The parent may hand it on to its own parent, which is not
 * raised again. */
typedef struct EngineProtocolWindowCommandEvent
{
    void* window;         /* the window it is sent to (the sender's parent) */
    void* sender;         /* the window that sends it, e.g. the button */
    int32_t commandId;    /* the sender's id (the "id" of its layout, e.g. 600101) */
    int32_t commandType;  /* 1: clicked; a StringsListBoxWnd sends 5 when its selection changed,
                           * 4 when an item was chosen (double click?) */
} EngineProtocolWindowCommandEvent;

/* SavedGames (since API 1.3): the game is about to be saved into a save folder (its objects go to
 * <mapsFolder>\currentmap.xml; the folder's parent is the save slot, e.g.
 * data/profiles/player\saves\00000000). Objects with the not-saved flag (layouts
 * objectNotSaved) are left out. */
typedef struct EngineProtocolGameSavingEvent
{
    const char* mapsFolder;  /* e.g. "data/profiles/player\saves\00000000\maps"; never null */
} EngineProtocolGameSavingEvent;

/* SavedGames (since API 1.3): the save after GameSaving is over. */
typedef struct EngineProtocolGameSavedEvent
{
    const char* mapsFolder;
    int32_t saved;  /* nonzero: the game says it was saved */
} EngineProtocolGameSavedEvent;

/* SavedGames (since API 1.3): the save window or the quick save saves the game
 * (SavesManager::SaveGame): saveName is the folder in the current profile's saves, description what
 * the save list shows. Block: nothing is saved, the game gets result (nonzero: as saved; SaveGame
 * saves with these). On the game thread. */
typedef struct EngineProtocolSaveGameRequestEvent
{
    const char* description;  /* never null */
    const char* saveName;     /* e.g. "00000003"; never null */
    int32_t quick;            /* nonzero: the quick save */
    int32_t result;           /* Block: what the game gets (0 failed) */
} EngineProtocolSaveGameRequestEvent;

/* SavedGames (since API 1.3): the load window or the quick load loads a saved game of the
 * current profile (SavesManager::LoadGame; GameLoading follows when it goes on). Block: nothing is
 * loaded, the game gets result (nonzero: as loaded; LoadSavedGame loads one). On the game thread. */
typedef struct EngineProtocolLoadGameRequestEvent
{
    const char* saveName;  /* e.g. "00000003"; never null */
    int32_t result;        /* Block: what the game gets (0 failed) */
} EngineProtocolLoadGameRequestEvent;

/* Gun (since API 1.3): a gun not firing is told to fire (Gun::SetFiring(true): the player's fire
 * handler, a vehicle's fire of a gun, Lua FireFromWeaponCustom, the AI) - who does it: caller is the
 * return address in hta.exe as an offset from its base (0: not in hta.exe). Raised before the call
 * (the gun may not shoot: rate of fire, ammunition). For diagnostics. On the game thread. */
/* Vehicle (since API 1.3): the AI orders a vehicle to shoot at a target (Vehicle::FireAt, from its
 * behaviours: bursts, its guns aimed at the target and fired) or to stop (fire 0). Block: nothing
 * of it is done (the vehicle's guns stay as they are). On the game thread. */
typedef struct EngineProtocolVehicleAiFireEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t fire;  /* nonzero: shoot */
} EngineProtocolVehicleAiFireEvent;

/* PhysicObject (since API 1.3): a script placed a physics object (Lua obj:SetPosition - e.g. a
 * building of server.lua's CreateNewDummyObject, after its model and rotation - or, since API 1.51,
 * vehicle:SetGamePositionOnGround, a cutscene's move of the player's truck). Raised once it
 * stands at its place, before the game's next physics step: nothing has touched it yet. Game thread. */
typedef struct EngineProtocolScriptObjectPlacedEvent
{
    int32_t objectId;
    void* object;
    float position[3];  /* x, y, z: its world position, as Lua GetPosition gives it */
} EngineProtocolScriptObjectPlacedEvent;

typedef struct EngineProtocolGunFiringStartedEvent
{
    int32_t gunObjectId;
    void* gun;
    uint32_t caller;
} EngineProtocolGunFiringStartedEvent;

/* Gun (since API 1.3): a vehicle's order to one of its guns changed, as the player's fire gives it
 * every frame for every gun of its fire groups (Vehicle::FireGunByPart, [hooks] vehicle-fire-gun;
 * FireVehicleGun gives it too): fire on (the trigger held for that gun, whether it shoots this
 * frame or not: turning, recharging) or off. Raised after the order, only when it is not the
 * gun's last one (a tap: on, then off the next frame). Game thread. */
typedef struct EngineProtocolGunFireOrderEvent
{
    int32_t vehicleObjectId;
    int32_t gunObjectId;
    int32_t fire;  /* 1 on, 0 off */
} EngineProtocolGunFireOrderEvent;

/* The talking player a dialog choice is decided for (GetDialogHello and on, since API 1.3): for the
 * call, the vehicle of vehicleObjectId is the player's (the conditions about the player's vehicle and
 * its trunk) and money the player's money; -1: the player's own. */
typedef struct EngineProtocolDialogPlayer
{
    int32_t vehicleObjectId;
    int32_t money;
} EngineProtocolDialogPlayer;

/* A town job's line of a conversation (SetDialogSelection, since API 1.3). */
typedef struct EngineProtocolDialogJobLine
{
    int32_t questObjectId;  /* the job (a DynamicQuest object) */
    char replyName[64];     /* its line's reply, zero-terminated */
} EngineProtocolDialogJobLine;

/* What a reply's result asked of the talk window (RunDialogReplyResultEffects, since API 1.3). */
typedef int32_t EngineProtocolDialogEffect;
enum
{
    EngineProtocolDialogEffect_JobsShown = 1,  /* ConversationWnd:ShowDynamicQuestsMenu(): the npc's town jobs listed */
    EngineProtocolDialogEffect_JobTaken = 2,   /* ConversationWnd:GetCurrentDynamicQuest():Take() */
    EngineProtocolDialogEffect_Ended = 4       /* the conversation ended (EndConversation, LeaveTown, TalkWithNpcDlg:Hide) */
};

/* ApplicationFocus (since API 1.3): the game window was activated or deactivated (WM_ACTIVATEAPP:
 * alt-tab, minimize, another window clicked and back). While it is not active the game stops (its
 * message pump waits, its update is skipped): nothing of an extension runs until it is active again;
 * the deactivation comes before that. Game thread. */
typedef struct EngineProtocolApplicationFocusEvent
{
    int32_t active;  /* 1 activated, 0 deactivated */
} EngineProtocolApplicationFocusEvent;

/* InfectionZone (since API 1.3): an infection zone's update is about to run (every frame of the
 * level): it follows whether the player's vehicle is inside it and, while one is, sends its gang
 * (an InfectionTeam). Block: skipped this frame, nothing of it changes and no gang comes. With
 * physics anchors (SetVehiclePhysicsAnchor) each of them counts as the player's vehicle for the
 * zones and their gangs. Game thread. */
typedef struct EngineProtocolInfectionZoneUpdateEvent
{
    int32_t zoneId;  /* the zone's object id */
} EngineProtocolInfectionZoneUpdateEvent;

/* GamePause (since API 1.3): a window that stops the game opened (the Esc menu, the inventory,
 * journal, map and town panel, a talk with an NPC, a script's message box: the game pauses) or the
 * last of them closed (it goes on). Raised as the game decides it, also while SetPauseAllowed(0)
 * keeps the world running: then it tells what the game would do. Not for SetLevelHeld's pause
 * or F8. Game thread. */
typedef struct EngineProtocolGamePauseEvent
{
    int32_t paused;  /* 1 a pausing window opened, 0 none is left */
} EngineProtocolGamePauseEvent;

/* The player's own nav point of a level (the level map's nav point button; one per level, a new
 * one takes the old one's place) set or removed: by the player on the map, a saved game's load
 * (set), or SetUserNavPoint (byApi 1). Game thread. (since API 1.3) */
typedef struct EngineProtocolUserNavPointEvent
{
    const char* levelName;  /* the level the point is on */
    int32_t present;        /* 1 set (at position), 0 removed */
    float position[3];      /* x, y, z; zeros when removed */
    int32_t byApi;          /* 1: made by SetUserNavPoint */
} EngineProtocolUserNavPointEvent;

/* UserInterface (since API 1.3): the in-game panel (IW_DLG_MOTHER_PANEL: inventory, journal, map,
 * quest log, a town's pages) selected a page - a click on its tab, the UI manager showing one of
 * its windows, entering a town (the town's own page), ShowUiMotherPanelPage. Raised after it. */
typedef struct EngineProtocolMotherPanelPageEvent
{
    int32_t page;    /* 0..2 its own pages, 3 the inventory, 4, 5 a town's bar, 6 its additional
                      * building, 7 the town's own page; another (EngineWindows::MotherPanelNoPage):
                      * no page, every one closed and no tab selected */
    int32_t opened;  /* 1 the page was opened, 0 only selected (its tab) */
} EngineProtocolMotherPanelPageEvent;
/* A square of a level's grid on the level map shown (its fog of war: 128 x 128 m squares, row by
 * row from the level's corner): the one under the player's vehicle, or one of a script's area.
 * Not for OpenMapCell's. Game thread. (since API 1.3) */
typedef struct EngineProtocolMapCellOpenedEvent
{
    const char* levelName;
    int32_t cell;  /* the square's index in the level's grid */
} EngineProtocolMapCellOpenedEvent;

/* A gun's shot, any vehicle's or turret's:
 * - a BulletLauncher's (a machine gun's, a cannon's: its bullet is a ray from the muzzle as long as
 *   the gun's firing range, whose hit is the ray's contact in the next collision pass): told as the
 *   bullet is about to be pointed, its spread rolled. Game thread. (since API 1.3)
 * - a launcher's whose shell flies (a RocketLauncher, PlasmaBunchLauncher, Mortar - their volley
 *   launchers too - or MinePusher; no spread): told once the shell is made. (since API 1.25) */
typedef struct EngineProtocolGunShotEvent
{
    int32_t gunObjectId;      /* the BulletLauncher or launcher */
    int32_t weaponObjectId;   /* the gun in its vehicle's slot: itself, or the CompoundGun it is a member of */
    int32_t memberIndex;      /* its place among the CompoundGun's guns (GetGunMember); 0 for a plain gun */
    int32_t vehicleObjectId;  /* the vehicle it is on; -1: none */
    float muzzle[3];          /* where the ray or shell starts (a MinePusher's mine lies behind its truck) */
    float direction[3];       /* the ray's direction, with the spread; the shell's */
    int32_t byApi;            /* 1: FireGunShot's */
    int32_t targetObjectId;   /* a rocket's target, which it steers toward (SetGunTargetObject); -1: none,
                               * and for every other gun (since API 1.25) */
} EngineProtocolGunShotEvent;

/* A FireGunShot with targets has been tried in its collision pass, its hit (if any) done: what the
 * ray hit. In the order of the shots. Game thread. (since API 1.3) */
typedef struct EngineProtocolGunShotResolvedEvent
{
    int32_t gunObjectId;
    int32_t hit;               /* nonzero: the ray hit something */
    int32_t vehicleObjectId;   /* the vehicle it hit, its part or wheel; -1: none (the ground, nothing; a wheel of a
                                * vehicle that is none of the targets may give -1 too) */
    float distance;            /* from the muzzle; 0 without a hit */
    int32_t targetGeoms;       /* the targets' geoms the ray met placed for them; -1: the bullet was gone
                                * before the test (hit in the game's own pass, not rewound) */
} EngineProtocolGunShotResolvedEvent;

/* A vehicle for FireGunShot to hit as it was: its position and rotation then (x, y, z, w), as
 * GetPosition / GetRotation gave them. */
typedef struct EngineProtocolShotRewindTarget
{
    int32_t vehicleObjectId;
    float position[3];
    float rotation[4];
} EngineProtocolShotRewindTarget;

/* A barricade of the level (class Barricade: sandbag walls and a turret, its children) loads from
 * XML - the level's dynamic scene, or a serialized object (LoadObjectXml) - and is about to roll its
 * probability: a failed roll removes it, and each game that loads the level fresh rolls on its own
 * (a saved game's load keeps its barricades, no roll). Block: it is kept, no roll. Game thread.
 * (since API 1.3) */
typedef struct EngineProtocolBarricadeRollEvent
{
    int32_t objectId;  /* the barricade (loaded, its children too) */
} EngineProtocolBarricadeRollEvent;

/* StaticAutoGuns (since API 1.3): a turret of the level (class StaticAutoGun, not a vehicle: its
 * pillbox "DOT" and its gun "CANNON") is about to be damaged (a shell, a bullet, an
 * explosion). The engine then lowers its health by the amount (none below 0.01; none from a side
 * that tolerates the turret's) and keeps the source as its last damage source; at health 0 it dies
 * (StaticAutoGunDestroyedEvent). Block: no damage at all. Not raised for DamageStaticAutoGun.
 * Game thread. */
typedef struct EngineProtocolStaticAutoGunDamageEvent
{
    int32_t objectId;
    void* turret;
    int32_t damageSourceObjectId;  /* what does the damage (e.g. the vehicle that fired); -1: none */
    float amount;
} EngineProtocolStaticAutoGunDamageEvent;

/* StaticAutoGuns (since API 1.3): a turret died - its health reached 0: its gun came off, its
 * pillbox shows its destroyed model, its explosion played, it is dead. Game thread. */
typedef struct EngineProtocolStaticAutoGunDestroyedEvent
{
    int32_t objectId;
    void* turret;
    int32_t damageSourceObjectId;  /* its last damage source (what killed it); -1: none */
} EngineProtocolStaticAutoGunDestroyedEvent;

/* SavedGames (since API 1.3): a saved game is about to be loaded from this folder; its
 * LevelLoaded follows. */
typedef struct EngineProtocolGameLoadingEvent
{
    const char* mapsFolder;
} EngineProtocolGameLoadingEvent;

/* Vehicle::SetHeadlights: the engine turns a vehicle's headlights on or off - the player's lights
 * key, and every frame each vehicle that is not the player's (on at night, off by day). Raised
 * only when they change. Block keeps them as they are (SetVehicleHeadlights still sets them). */
typedef struct EngineProtocolVehicleHeadlightsEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t on;
} EngineProtocolVehicleHeadlightsEvent;

/* Vehicle::SetHorn: the engine starts or stops a vehicle's horn - the player's controls every
 * frame (sounding while the horn button is held), a script's vehicle:SetHorn. Raised only when it
 * changes. Block keeps it as it is (SetVehicleHorn still sets it). */
typedef struct EngineProtocolVehicleHornEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t on;
} EngineProtocolVehicleHornEvent;

/* Vehicle::UpdateAim: the player's truck starts (VehicleAimStarted) or stops (VehicleAimStopped)
 * aiming at a vehicle - the vehicle under the cursor changed (a wheel counts as its vehicle; a
 * static auto gun counts too). From one vehicle to another: Stopped for the first, then Started
 * for the other. Only a player-controlled vehicle aims (its cursor target, layout
 * vehicleCursorTarget). */
typedef struct EngineProtocolVehicleAimEvent
{
    int32_t objectId;        /* the aiming vehicle */
    void* vehicle;
    int32_t targetObjectId;  /* the vehicle it aims at / aimed at */
} EngineProtocolVehicleAimEvent;

/* Vehicle::Die of the player's vehicle (since API 1.3): its health reached 0 and it is destroyed
 * (it explodes and stays as a wreck), which for the player's vehicle also runs the player's
 * death: its sounds, Lua PlayerDead (the camera flies around the wreck) and then the death menu.
 * Block: the vehicle is destroyed all the same, without the player's death (e.g. the extension
 * lets the player watch a teammate instead, SetCameraVehicle); the wreck is not
 * player-controlled (layouts vehiclePlayerControlled 0), as the engine reads a player-controlled
 * vehicle's chassis without checking it is there. */
typedef struct EngineProtocolPlayerVehicleDestroyedEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t damageSourceObjectId;  /* its last damage source (layouts objectLastDamageSource), -1: none */
} EngineProtocolPlayerVehicleDestroyedEvent;

/* Vehicle::Damage (since API 1.3): a vehicle is about to be damaged - a shell, a bullet, an
 * explosion, a ram. Not raised in god mode (Lua setGodMode: the vehicle takes no damage at all).
 * The engine then scales the amount (the vehicle's armor, the AI's damage coefficients) and lowers
 * the damaged part's durability and the vehicle's health. Block: no damage at all - its health,
 * its parts and its last damage source stay as they are (health set directly, e.g. Lua
 * SetHealth, is not damage). A listener that blocks may set hitMarksOnly: the hit part then still
 * gets its bullet hole, as the engine makes it, but nothing is lost - no health, no part
 * durability, no breakable group health (its visual state stays). */
typedef struct EngineProtocolVehicleDamageEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t damageSourceObjectId;  /* what does the damage (e.g. the vehicle that fired); -1: none */
    float amount;                  /* before the vehicle's armor */
    int32_t damageType;            /* the engine's damage type */
    int32_t hitMarksOnly;          /* in/out, 0; only with Block (since API 1.3) */
} EngineProtocolVehicleDamageEvent;

/* Vehicle::Damage has just run (since API 1.3): the hit is decided and queued, its loss not done yet
 * (VehicleHealthLostEvent tells it, up to a frame later). VehicleDamage's Block leaves no damage and
 * no such event. */
/* A vehicle's health fell through an "hp" modifier (since API 1.3): a hit's queued loss (the armor
 * applied) or a script's or Lua's set health; no frame has shown it yet. A listener may set
 * healthAfter (in/out) to what the vehicle shall have, written at once. Game thread. */
typedef struct EngineProtocolVehicleHealthLostEvent
{
    int32_t objectId;
    void* vehicle;
    float healthBefore;
    float healthAfter;
} EngineProtocolVehicleHealthLostEvent;

/* A health or fuel change ("hp", "maxhp", "fuel", "maxfuel" modifier) of a vehicle that has no CHASSIS part was
 * dropped (since API 1.46): the game reads that part for them without checking it is there, so it would crash.
 * The game itself makes no vehicle without its CHASSIS that still has parts to hit; a listener learns of one
 * (logged by EngineProtocol once for a burst on one vehicle). Raised for each dropped modifier. Game thread. */
typedef struct EngineProtocolVehicleModifierDroppedEvent
{
    int32_t objectId;
    void* vehicle;
    const char* modifierName;  /* the property it would change, e.g. "hp" */
} EngineProtocolVehicleModifierDroppedEvent;

/* A boss's update is about to run (since API 1.50): the update of a boss object that has a logic of its own - Boss02
 * (r2m1's walking ParisBoss), its arm Boss02Arm (a part of it), Boss04 (r2m1's UFO) and its drones Boss04Drone. Each
 * takes the game's player vehicle as its target. A listener may name the target: targetVehicleId, an existing vehicle,
 * is the game's player vehicle for this one update (as Lend: nothing else changes). Blocked: the object runs only its
 * base update (a physics object's; the arm's a part's) - it does not move, aim, fire or make anything of its own.
 * Every update of every such object: keep the listener short. Game thread. */
typedef struct EngineProtocolBossUpdateEvent
{
    int32_t objectId;
    void* object;
    int32_t targetVehicleId;  /* in: -1; out: the vehicle it takes as the player's for this update (-1: the game's) */
} EngineProtocolBossUpdateEvent;

/* One damage as the game hands it to an object's Damage (its damage info). */
typedef struct EngineProtocolBossDamage
{
    int32_t sourceId;    /* what does the damage, -1: none */
    int32_t damagerId;   /* what hit: the shell, the blast, a ramming vehicle; -1: none */
    float amount;        /* before the object's own scaling */
    int32_t type;
    const char* partName; /* the hit part's slot name, "" for none (only during the event or the call) */
    float hit[9];        /* the hit point and two directions, in the hit part's own space */
    int32_t decal;
} EngineProtocolBossDamage;

/* A boss's object is about to take a damage (since API 1.50): a boss, its arm, its part, its drone, its station or a
 * load its arm made (the classes of the game's Monsters folder). Blocked: the object takes nothing of it. Not raised
 * for ReplayBossDamage. Game thread. */
typedef struct EngineProtocolBossDamageEvent
{
    int32_t objectId;
    void* object;
    EngineProtocolBossDamage damage;
} EngineProtocolBossDamageEvent;

/* A boss's part plays an action of its model (since API 1.51): the walk or stand of Boss02's platform, an attack,
 * block or charge of its arm - each part of a boss object (BossDamageEvent's classes) whose PlayAction runs. Raised
 * before it plays; not for PlayBossAction. Game thread. */
typedef struct EngineProtocolBossActionEvent
{
    int32_t objectId;      /* the boss object the part belongs to */
    void* object;
    const char* partName;  /* the part's slot name (only during the event) */
    int32_t action;        /* the model's action index */
    int32_t force;         /* nonzero: played again even when it is the one playing */
} EngineProtocolBossActionEvent;

/* A load a boss's arm made (BossMetalArmLoad) explodes (since API 1.51): thrown, it hit something, or its health ran
 * out. Raised before its explosion effect, its blast wave and its removal; not for ExplodeBossLoad. Game thread. */
typedef struct EngineProtocolBossExplosionEvent
{
    int32_t objectId;
    void* object;
} EngineProtocolBossExplosionEvent;

/* A boss's arm (Boss02's, a BossArm part) turned towards its target (since API 1.52): raised after each of its turns,
 * every update while its logic aims it. Not for TurnBossArm. Game thread. */
typedef struct EngineProtocolBossArmTurnEvent
{
    int32_t objectId;     /* the boss object the arm belongs to */
    void* object;
    float direction[3];   /* the way the arm faces now, in the world (flat: its y about 0) */
} EngineProtocolBossArmTurnEvent;

/* Boss02's progress changed (since API 1.53): what the game's boss indicator shows of it - its state (an index into
 * its prototype's States) and the loads exploded in its arm in that state. Its health does not count: only its logic
 * changes these (its NextState, the arm's exploded load). Raised after the change. Not for SetBossProgress. Game
 * thread. */
typedef struct EngineProtocolBossProgressEvent
{
    int32_t objectId;
    void* object;
    int32_t state;
    int32_t explodedLoads;
} EngineProtocolBossProgressEvent;

/* A boss's arm took a load at its hand or let it go (since API 1.55): Boss02's arm at its action's frames (it takes the
 * load it made, then throws it); after its update. object is the boss, loadId the held load's id (-1: none any more).
 * Not for HoldBossLoad. Game thread. */
typedef struct EngineProtocolBossArmHoldEvent
{
    int32_t objectId;
    void* object;
    int32_t loadId;
} EngineProtocolBossArmHoldEvent;

/* Two vehicles touch (since API 1.56): a part of each in one contact of the physics' collision pass, about to go to the
 * game's handler of such a pair, which works out the ram's damage from the two bodies' speed at point along normal
 * (above a threshold, squared, times their masses) and gives it to both (VehicleDamageEvent, damage type 1, the other
 * vehicle the source). Blocked: the handler does nothing (no damage, no sparks); the physics still makes the contact's
 * joints. Not raised for RunVehicleContact's contact. Game thread. */
typedef struct EngineProtocolVehicleContactEvent
{
    int32_t vehicleObjectId;
    void* vehicle;
    int32_t otherVehicleObjectId;
    void* otherVehicle;
    const char* slotName;         /* the touching part's slot in vehicle (only during the event) */
    const char* otherSlotName;    /* ... in otherVehicle */
    float point[3];
    float normal[3];              /* as the physics gives it */
    float linearVelocity[3];      /* vehicle's */
    float otherLinearVelocity[3]; /* otherVehicle's */
} EngineProtocolVehicleContactEvent;

/* A contact of two vehicles for RunVehicleContact: the parts in slotName and otherSlotName touching at point along
 * normal, each vehicle with that linear velocity and no spin while the game works out its damage. */
typedef struct EngineProtocolVehicleContact
{
    int32_t vehicleObjectId;
    const char* slotName;
    int32_t otherVehicleObjectId;
    const char* otherSlotName;
    float point[3];
    float normal[3];
    float linearVelocity[3];
    float otherLinearVelocity[3];
} EngineProtocolVehicleContact;

typedef struct EngineProtocolVehicleDamagedEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t damageSourceObjectId;  /* what did the damage (e.g. the vehicle that fired); -1: none */
    int32_t damageType;            /* the engine's damage type; -1: none given */
} EngineProtocolVehicleDamagedEvent;

/* Radio (since API 1.3): a vehicle first sees another (the radio's first sight, from the game's
 * perception), before the radio's phrases: when the observer is on the player's side and that side
 * rates the seen one's hostile, the player's character says a phrase (data\sounds\radio\radiosounds.xml,
 * group "player": first_see_other) - for any vehicle on the player's side, not only the player's -
 * and the seen one's group answers. Block: no phrase. On the game thread. */
typedef struct EngineProtocolRadioFirstSeeEvent
{
    int32_t observerObjectId;  /* what saw (the message's sender: a vehicle or a team); -1: none */
    int32_t seenObjectId;      /* what it saw; -1: none */
} EngineProtocolRadioFirstSeeEvent;

/* ObjectContainer (since API 1.3): the player's vehicle is about to pass to another map - a script's
 * PassToMap (a map's exit trigger), a map exit location, a passage object; the level change follows
 * after the frame (immediate: at once). Block: it stays in this level, no level is loaded. On the
 * game thread. */
typedef struct EngineProtocolPassToMapEvent
{
    const char* mapName;       /* the map to load ("r1m2"); never null */
    const char* locationName;  /* where the vehicle comes out there ("FromR1M1"); never null */
    int32_t angle;             /* its heading there in degrees; -1: the location's own */
    int32_t immediate;         /* nonzero: the level changes at once, not after the frame */
} EngineProtocolPassToMapEvent;

/* The states of a breakable object (a tree, fence, barrel, post, lamppost, wall of the level). */
typedef int32_t EngineProtocolBreakableState;
enum
{
    EngineProtocolBreakableState_Standing = 0,   /* static, as the level placed it */
    EngineProtocolBreakableState_Loose = 1,      /* knocked loose: its physics body falls, is pushed */
    EngineProtocolBreakableState_Destroyed = 2   /* its broken model, splinters; removed some time later */
};

/* BreakableObject::SetState (since API 1.3): a breakable object's state changes - a truck part, a
 * wheel or a shell hit it, an explosion reached it, or a script (Lua SetEnabled / SetDestroyed).
 * Raised only for a change. Block: it stays as it is (SetBreakableObjectState still sets it). */
typedef struct EngineProtocolBreakableObjectStateEvent
{
    int32_t objectId;
    void* object;
    EngineProtocolBreakableState state;          /* the new one */
    EngineProtocolBreakableState previousState;
} EngineProtocolBreakableObjectStateEvent;

/* ObjectContainer (since API 1.3): an object leaves the object table (deleted, e.g. a broken tree
 * some time after it broke, or kept alive by a level unload); any object, vehicles too (they also
 * raise VehicleRemoved). Raised while it still exists; its id is not valid afterwards. */
typedef struct EngineProtocolObjectRemovedEvent
{
    int32_t objectId;
    void* object;
} EngineProtocolObjectRemovedEvent;

/* Input (since API 1.3): the game's input plugin took the mouse for this frame (its Update, every
 * frame before the game reads the mouse: the cursor, the driving camera, the guns' fire). Block:
 * for this frame the game sees no movement, no wheel and no button held. */
/* A dialog reply as the game loaded it (GetDialogReply, since API 1.3). */
typedef struct EngineProtocolDialogReply
{
    const char* text;    /* what it says (windows-1251), as its file has it */
    int32_t picked;      /* 1: a reply the player picks ("PLAYER"), 0: the npc's line ("NPC") */
    const char* result;  /* its result script; empty: none */
} EngineProtocolDialogReply;

typedef struct EngineProtocolMouseInputEvent
{
    int32_t deltaX;    /* the movement since the last frame (DirectInput's units) */
    int32_t deltaY;
    int32_t wheel;
    uint32_t buttons;  /* held: bit n is button n (0 left, 1 right, 2 middle) */
} EngineProtocolMouseInputEvent;

/* Radar (since API 1.3): a script changed what the radar shows (its Lua methods AllowNavPoints,
 * AllowVehicles, AllowTurrets, AllowDistances, SetScanRadius; dialoghelpers.lua SetRadarUpgrade
 * calls them), after the change. Its state is in the layouts' radar fields. */
typedef struct EngineProtocolRadarChangedEvent
{
    void* radar;  /* the radar window (RadarWnd); null when there is none */
} EngineProtocolRadarChangedEvent;

/* Input (since API 1.3): a key went down or up and reaches the key bindings (the game's impulses:
 * driving, the guns, the camera, the panels' keys) - not while the game's console takes the
 * keyboard or a window of the game uses the key. Raised before the gameplay input switch
 * (SetGameplayInputEnabled), so also while the keyboard's is off. Block: the key bindings do not
 * get it; block only key downs (a blocked release leaves the key held). */
typedef struct EngineProtocolKeyboardInputEvent
{
    int32_t keyCode;    /* DirectInput key code (DIK_*): 0x1C Enter, 0x9C keypad Enter, 0x01 Esc, 0x0E Backspace */
    int32_t pressed;    /* 1 down, 0 up */
    int32_t character;  /* what the key types in the player's keyboard layout, in its ANSI code page
                         * (the game's input plugin, ToAsciiEx: what its edit boxes get); 0: none */
} EngineProtocolKeyboardInputEvent;

/* Vehicle::DropChest (since API 1.3): a dying vehicle (Vehicle::Die, every vehicle) is about to
 * drop its loot. While the game's VehiclesDropChests setting is on, the engine creates a chest
 * ("vanishingChest", class Chest; ObjectCreated follows) by the wreck, throws it up and moves into
 * it, by chance, the vehicle's cargo and its guns; an empty one is removed again. Block: no chest,
 * the loot stays with the wreck (e.g. a co-op client, whose chests are the host's). */
typedef struct EngineProtocolVehicleDropChestEvent
{
    int32_t objectId;
    void* vehicle;
    /* set by a listener (since API 1.39): nonzero, the vehicle's guns stay on it, only its cargo can go into the
     * chest (the drop's gun chance is 0 for this drop). It runs inside the vehicle's death, before any of its parts
     * breaks off and before it is marked dead: the vehicle is whole there. */
    int32_t keepGuns;
} EngineProtocolVehicleDropChestEvent;

/* The states of a town's gate (Town, since API 1.3). The town opens it for the player's truck to
 * drive in (the player honks at it: the truck is driven in under a cinematic) and closes it once
 * the truck has passed; it blocks in every state but Open. */
typedef int32_t EngineProtocolTownGateState;
enum
{
    EngineProtocolTownGateState_Closed = 0,
    EngineProtocolTownGateState_Opening = 1,  /* its animation plays; still blocks */
    EngineProtocolTownGateState_Open = 2,
    EngineProtocolTownGateState_Closing = 3   /* its animation plays; blocks */
};

/* A ware a town's shop trades (an Article of the town's Workshop, since API 1.3). Its price
 * factors are rolled for each game and its price follows the stock, so two games show different
 * prices for the same town unless one takes the other's (SetTownArticle). */
typedef struct EngineProtocolArticle
{
    int32_t prototypeId;        /* the ware's prototype (the same in every game) */
    int32_t amount;             /* in stock */
    int32_t minCount;           /* read only: the stock regenerates between these */
    int32_t maxCount;
    float dispersionFactor;     /* the price factor rolled for this game (not saved) */
    float randomCoefficient;    /* "RandomPriceCoefficient" */
    float externalCoefficient;  /* "ExternalPriceCoefficient" */
    uint8_t exported;           /* read only: the town sells it (else for 1000 times its price) */
    uint8_t imported;           /* read only: the town pays its full price (else a third) */
    uint8_t regenerates;        /* the stock regenerates over time ("AmountDynamic" 1) */
    uint8_t reserved;
    int32_t buyPrice;           /* read only: what the player pays for one now */
    int32_t sellPrice;          /* read only: what the player gets for one now */
} EngineProtocolArticle;

/* A town's storages (since API 1.3): what its workshops keep to sell besides the wares, by kind
 * (the town's shop has Goods and GunsAndGadgets, its vehicle shop CabinsAndBaskets and Vehicles).
 * The level's file fills them as it loads (the trucks, cabins and baskets for sale), the town fills
 * GunsAndGadgets once at its first update (random guns, random affixes); then they change only by
 * trade (an object put in or taken out raises ObjectRepositoryChangedEvent). */
typedef int32_t EngineProtocolStorageKind;
enum
{
    EngineProtocolStorageKind_Goods = 0,
    EngineProtocolStorageKind_CabinsAndBaskets = 1,
    EngineProtocolStorageKind_Vehicles = 2,
    EngineProtocolStorageKind_GunsAndGadgets = 3,
    EngineProtocolStorageKind_Count = 4
};

/* (Repository)::PutIntoChest (since API 1.3): what is left in a repository goes into a new chest
 * ("someChest", ObjectCreated follows during the same call) at a place on the ground - a vehicle's
 * items that do not fit into its cargo (Vehicle::AddItems: a script gives the player more than its
 * truck takes) or the rest of the chests' items the player took (the ground repository). The
 * chests its items came from give them up first (an emptied one is removed). Raised before. */
typedef struct EngineProtocolRepositoryOverflowEvent
{
    void* repository;  /* e.g. a vehicle's cargo or ground repository (layouts vehicleCargoRepository) */
    float x, y, z;     /* where the chest is made */
} EngineProtocolRepositoryOverflowEvent;

/* The player asks to take the chests near its truck (the HUD's "take" key / button; since API
 * 1.3): the game takes what fits into the truck (guns onto free gun slots, the rest into the
 * trunk) and leaves the rest in a chest, or, when nothing was taken, opens the inventory window.
 * Raised before. Block: nothing is taken and no window opens (see TakeFromChests,
 * OpenInventoryWindow). */
typedef struct EngineProtocolPlayerTakeChestsEvent
{
    void* panel;  /* the game's HUD panel (MotherPanel) */
} EngineProtocolPlayerTakeChestsEvent;

/* The inventory window (since API 1.3): a vehicle's trunk, gun slots and ground (the items of the
 * chests near it, taken out of them while it is open) - the player drags items between them.
 * Opened: after it opened (the ground is filled). Closing: before it closes - the trunk, slots and
 * ground are as the player left them (the ground repository still lists the chests its items came
 * from, layouts repositoryChests). Closed: after - the rest of the ground went into a new chest
 * (RepositoryOverflowEvent during the close). */
typedef int32_t EngineProtocolInventoryWindowState;
enum
{
    EngineProtocolInventoryWindowState_Opened = 0,
    EngineProtocolInventoryWindowState_Closing = 1,
    EngineProtocolInventoryWindowState_Closed = 2
};

typedef struct EngineProtocolInventoryWindowEvent
{
    void* window;                                /* the game's GroundWnd (the window's ground) */
    int32_t vehicleId;                           /* the object id of the vehicle it shows (-1: none) */
    EngineProtocolInventoryWindowState state;
} EngineProtocolInventoryWindowEvent;
/* Town::OpenGate / CloseGate (since API 1.3): a town's gate starts to open (state Opening: the
 * town lets the player's truck in) or to close (Closing: the truck has passed it). Raised only for
 * a change (the town has a gate that is not opening / open, or closing / closed already). Block:
 * the gate stays as it is (the game goes on as if it had moved). The API's SetTownGateState and
 * LetVehicleIntoTown do not raise it. */
typedef struct EngineProtocolTownGateEvent
{
    int32_t objectId;                            /* the town's */
    void* town;
    EngineProtocolTownGateState state;           /* Opening or Closing */
    EngineProtocolTownGateState previousState;
} EngineProtocolTownGateEvent;

/* Town::OpenGateToPlayer (since API 1.3): a town is about to let a vehicle in - the player honked
 * inside its <town>_enter location and passed the town's checks (CanTownLetVehicleIn): the gate
 * opens (TownGateEvent), the vehicle is taken off the player's controls and driven along the
 * entry path under the entry cinematic, the town's window opens at its end. Raised only when the
 * town takes it (no other vehicle on its entry / exit path). Block: nothing happens. */
typedef struct EngineProtocolTownEnteringEvent
{
    int32_t townObjectId;
    void* town;
    int32_t vehicleObjectId;
    void* vehicle;
} EngineProtocolTownEnteringEvent;

/* The end of a town's entry cinematic (since API 1.3; the town's GE_SKIP / GE_END_CINEMATIC,
 * raised after the town handled it): the truck it let in (OpenGateToPlayer) is inside - the
 * town's window opens and the gate is put fully open at once (without TownGateEvent; the town
 * closes it only when the truck leaves again). Raised for an entry only (not at the end of the
 * exit cinematic). vehicle: the player's (null: none). A town without an entry path (r1m1's
 * TheGloohoe) has no cinematic: its window opens at once, and the event comes right after
 * OpenGateToPlayer (or LetVehicleIntoTown) with the vehicle it took. */
typedef struct EngineProtocolTownEnteredEvent
{
    int32_t townObjectId;
    void* town;
    int32_t vehicleObjectId;
    void* vehicle;
} EngineProtocolTownEnteredEvent;

/* The player asks to leave the town's window (its leave, or a talk's): before the UI's leave
 * (since API 1.3). Block: the town is not left and the panel keeps its town tabs; the panel's
 * leave button has closed the panel all the same (ShowTownWindow opens the town's window again),
 * and LeaveTownFromWindow leaves later, as asked, closing the panel as the game's leave does. */
typedef struct EngineProtocolTownLeaveAskedEvent
{
    int32_t quick;  /* nonzero: no exit cinematic */
} EngineProtocolTownLeaveAskedEvent;

/* A ghost RemoveVehicleGhostWhenPossible waited for is solid again: the physics' collision pass
 * found it touching no other vehicle (since API 1.3). Raised after that pass. */
typedef struct EngineProtocolVehicleGhostRemovedEvent
{
    int32_t objectId;  /* the vehicle */
} EngineProtocolVehicleGhostRemovedEvent;

/* Town::LeaveTown (since API 1.3): the player leaves the town's window - the truck is about to be
 * driven out along the town's exit path (under the exit cinematic unless quick). The town does
 * not touch its gate (it expects it open, as the entry left it) and closes it when the truck
 * reaches the end of the path (TownGateEvent). Raised before. */
typedef struct EngineProtocolTownLeavingEvent
{
    int32_t townObjectId;
    void* town;
    int32_t vehicleObjectId;
    void* vehicle;
    int32_t quick;  /* nonzero: no exit cinematic */
} EngineProtocolTownLeavingEvent;

/* Lua vehicle:SetCustomControlEnabled (since API 1.3): a script turns a vehicle's custom control
 * on or off - the vehicle is driven by script calls (SetThrottle, ...) instead of its AI, and its
 * guns follow the custom weapons target; with it off the vehicle's gunners aim and fire by
 * themselves. The level's cutscenes switch it on the player's vehicle (GetPlayerVehicle()).
 * Raised only when it changes. Block keeps it as it is. */
typedef struct EngineProtocolVehicleCustomControlEvent
{
    int32_t objectId;
    void* vehicle;
    int32_t enabled;
} EngineProtocolVehicleCustomControlEvent;

/* A vehicle's appearance changed (since API 1.3): a part put on one of its slots or taken off
 * (Vehicle::SetPart: the inventory window, the workshops, scripts, a new cabin's or basket's own
 * guns) or its skin set (Vehicle::SetSkin: the skin window, scripts). Raised after the change, for
 * every vehicle. slotName: the slot (valid during the call), null for the skin; skin: the skin
 * set, -1 for a part. */
typedef struct EngineProtocolVehicleAppearanceEvent
{
    int32_t objectId;
    void* vehicle;
    const char* slotName;
    int32_t skin;
} EngineProtocolVehicleAppearanceEvent;

/* A town workshop's service to the player's truck (since API 1.3), what the town window's service
 * page sells: a repair (the truck's health and its parts'), fuel, or ammunition (every gun's
 * charge and pool) - its "all" buttons (the whole truck) and its lists' items (one part or gun).
 * The player pays as the service is done (Player::AddMoney); with too little money a list's item
 * does nothing and an "all" button does what the money pays. Raised twice: stage Before (nothing
 * changed yet) and stage After (done), on the game thread, so a listener can compare the truck
 * and the money. Skin: the skin window's "buy" (a fixed price): the truck already shows the chosen
 * skin (choosing is free), buying makes it the paid one (skin), which the window puts back on the
 * truck when it is hidden. */
typedef int32_t EngineProtocolWorkshopService;
enum
{
    EngineProtocolWorkshopService_Repair = 0,
    EngineProtocolWorkshopService_Refuel = 1,
    EngineProtocolWorkshopService_Recharge = 2,
    EngineProtocolWorkshopService_Skin = 3
};

typedef int32_t EngineProtocolWorkshopServiceStage;
enum
{
    EngineProtocolWorkshopServiceStage_Before = 0,
    EngineProtocolWorkshopServiceStage_After = 1
};

typedef struct EngineProtocolWorkshopServiceEvent
{
    EngineProtocolWorkshopService service;
    EngineProtocolWorkshopServiceStage stage;
    int32_t vehicleObjectId;  /* the player's truck (-1: none) */
    void* vehicle;
    int32_t targetObjectId;   /* a list's item: the part, gun or truck it serves; -1: the whole truck */
    int32_t skin;             /* Skin: the skin the truck is paid for (0 .. 7; -1: none), else -1 */
} EngineProtocolWorkshopServiceEvent;

/* A town workshop's exchange window (since API 1.3): the player trades the truck's cabin, its
 * basket (and what each carries) or the whole truck for the workshop's, paying the difference
 * (price) - its "deal". Raised before (stage Before) and after (stage After: done or not, see
 * the truck and the money; a new truck is another vehicle then), on the game thread. */
typedef int32_t EngineProtocolWorkshopTradeKind;
enum
{
    EngineProtocolWorkshopTradeKind_Vehicle = 0,
    EngineProtocolWorkshopTradeKind_Cabin = 1,
    EngineProtocolWorkshopTradeKind_Basket = 2
};

typedef struct EngineProtocolWorkshopTradeEvent
{
    EngineProtocolWorkshopServiceStage stage;
    EngineProtocolWorkshopTradeKind kind;
    int32_t vehicleObjectId;  /* the player's truck (-1: none) */
    void* vehicle;
    int32_t price;            /* the workshop's chosen items less the player's (-1: not known) */
} EngineProtocolWorkshopTradeEvent;

/* A town workshop's exchange window as the player uses it (since API 1.3): the player's truck and
 * the workshop's (tradeVehicleObjectId: for a cabin or basket a try-on truck of the player truck's
 * kind with the workshop's part on it, for the whole truck the workshop's truck for sale) side by
 * side. Each drag between them, and each "move all" button, moves the very gun, gadget or item
 * from one truck onto or into the other at once, before any deal; the window then lists both
 * trucks' items again and prices them. Stage Opened: the window shows the two trucks; Changed:
 * a truck of the window changed (a drag, a button, the deal's own exchange); Closing: the window
 * is reset and closed, after its deal (dealt 1: the deal's exchange ran, done or not, see
 * WorkshopTradeEvent) or its cancel (dealt 0: the player's items are back on the player's truck
 * and the workshop's part is off the try-on truck). Raised after Opened / Changed and before
 * Closing, on the game thread. */
typedef int32_t EngineProtocolTradeWindowStage;
enum
{
    EngineProtocolTradeWindowStage_Opened = 0,
    EngineProtocolTradeWindowStage_Changed = 1,
    EngineProtocolTradeWindowStage_Closing = 2
};

typedef struct EngineProtocolTradeWindowEvent
{
    EngineProtocolTradeWindowStage stage;
    EngineProtocolWorkshopTradeKind kind;
    void* window;                  /* the exchange window (an id of this window's use: Opened .. Closing) */
    int32_t workshopObjectId;      /* the workshop (a town's building) */
    int32_t vehicleObjectId;       /* the player's truck */
    int32_t tradeVehicleObjectId;  /* the workshop's truck beside it (-1: none) */
    int32_t playerPrice;           /* what the player's items fetch (-1: not known) */
    int32_t workshopPrice;         /* what the workshop's items cost (-1: not known) */
    int32_t dealt;                 /* Closing: 1 after the deal, 0 after the cancel */
} EngineProtocolTradeWindowEvent;

/* A gun or gadget the workshop exchange window drags from one truck's slot onto the other
 * truck's (since API 1.3): ExchangeVehiclePartMoving. */
typedef struct EngineProtocolSlotMove
{
    const char* fromSlot;  /* the slot of the truck it leaves (e.g. "CABIN_SMALL_GUN") */
    const char* toSlot;    /* the slot of the truck it goes onto */
} EngineProtocolSlotMove;

/* An item dragged from one interface window into another (since API 1.3): the trunk, a gun slot of
 * the truck, a town's shop, the ground, ... The window it comes from gives it and the one it is
 * dropped on takes it; between a town's shop window and the player's the game trades it then
 * (when the money lasts: see the money after). Also a ware bought from the list of the town
 * shop's wares (itemObjectId -1, count 1, PlayerBuys: made into the truck's trunk). Raised before
 * (stage Before) and after (stage After: given and taken, or not), on the game thread. */
typedef int32_t EngineProtocolItemTrade;
enum
{
    EngineProtocolItemTrade_None = 0,         /* no shop window in it */
    EngineProtocolItemTrade_PlayerBuys = 1,   /* it comes from the shop's window */
    EngineProtocolItemTrade_PlayerSells = 2   /* it goes into the shop's window */
};

typedef struct EngineProtocolItemDraggedEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t itemObjectId;  /* the item (a gun, a gadget, ...); -1: a stack of wares */
    int32_t prototypeId;   /* its prototype (-1: not known) */
    int32_t count;         /* how many (1 for an item) */
    EngineProtocolItemTrade trade;
    float condition;       /* the item's health over its maximum (0 .. 1, what a sale fetches its
                            * price by); 1 for wares and a ware bought */
} EngineProtocolItemDraggedEvent;

/* Weather (since API 1.3): the world's weather was applied (WeatherManager::Apply, Lua
 * UpdateWeather): the level's set-up, after leaving a town, Lua SetWeather / UpdateWeather, the
 * API's SetWeather / SetGameTime / SetDayTime. Only there the engine picks the part of the day
 * again. Also after a saved game's load put its weather and part of the day in use (they come
 * from the save, after the set-up's apply). It is what the world shows from now on. After the
 * call, game thread. */
typedef struct EngineProtocolWeatherAppliedEvent
{
    int32_t weather;  /* the weather in use (GetWeather); -1: none */
    int32_t dayTime;  /* the part of the day (GetDayTime): 0 .. 3, 3 night; -1: none */
} EngineProtocolWeatherAppliedEvent;

/* The game time (GetGameTime) changed other than by running on (since API 1.3), on the game
 * thread:
 *  - Set: the engine's clock was set (Lua SetGameTime, a saved game's load, ...), after it;
 *  - Resumed: the clock stood still (a cinematic, Lua PauseGameTime, the game paused or not
 *    updating the level) for at least a second of real time and runs again, after the level's
 *    update that moved it on.
 * The API's own SetGameTime does not raise it. */
typedef int32_t EngineProtocolGameTimeChange;
enum
{
    EngineProtocolGameTimeChange_Set = 0,
    EngineProtocolGameTimeChange_Resumed = 1
};

typedef struct EngineProtocolGameTimeChangedEvent
{
    EngineProtocolGameTimeChange change;
    int32_t stoodMilliseconds;  /* Resumed: how long (real time) the clock stood still; Set: 0 */
    int64_t before;             /* the game time before (milliseconds; -1: none) */
    int64_t after;              /* the game time now */
} EngineProtocolGameTimeChangedEvent;

/* A watched physics object (WatchPhysicsObject: a chest, a vehicle's splinter, ... - any object
 * with a physics body; since API 1.3) moved: after the level's update in which its transform
 * changed, once per update while its body is awake, and once more when its body falls asleep
 * (the physics lays a body still for a while to rest: moving 0, the transform it rests in). A body
 * at rest does not move, so nothing is raised for it until something wakes it (a push, a hit, a
 * velocity set). Position and rotation as Lua GetPosition / GetRotation give them. Game thread. */
typedef struct EngineProtocolPhysicsObjectMovedEvent
{
    int32_t objectId;
    void* object;
    float position[3];         /* x, y, z */
    float rotation[4];         /* quaternion x, y, z, w */
    float linearVelocity[3];   /* m/s */
    float angularVelocity[3];  /* rad/s */
    int32_t moving;            /* 0: it came to rest (the last event until it wakes again) */
} EngineProtocolPhysicsObjectMovedEvent;

/* A vehicle loses a part (since API 1.3): Vehicle::BreakOffPart - a wheel flies off (it stays a
 * physics object of its own for a while), a part (cabin, basket, gun) breaks into splinters (new
 * "vehicleSplinter" objects that fly; the part is removed) - or Vehicle::BlowOffPart - the part
 * is removed (the chassis of a wreck). A dying vehicle loses its parts by chance (Vehicle::Die),
 * scripts and wrecks too. Raised before (stage Before: a listener may block it, then nothing
 * happens) and after (stage After: done; the objects created in between are its splinters), on
 * the game thread. LoseVehiclePart's losses raise it too. */
typedef int32_t EngineProtocolVehiclePartLoss;
enum
{
    EngineProtocolVehiclePartLoss_BrokenOff = 0,
    EngineProtocolVehiclePartLoss_BlownOff = 1
};

typedef struct EngineProtocolVehiclePartLostEvent
{
    EngineProtocolWorkshopServiceStage stage;
    EngineProtocolVehiclePartLoss loss;
    int32_t vehicleObjectId;
    void* vehicle;
    int32_t partObjectId;
    void* part;
    const char* slotName;  /* a part's slot ("CABIN", "BASKET", a gun's); "" for a wheel */
    int32_t wheelIndex;    /* a wheel: its index among the vehicle's wheels; -1 for a part */
    float force;           /* BrokenOff: what the engine breaks it off with; BlownOff: 0 */
} EngineProtocolVehiclePartLostEvent;

/* A vehicle's wheel is shot, for the first time (Wheel::Break; since API 1.3): it then shows as
 * broken, with its effect, until it is gone; the vehicle drives and collides as before. Block: it
 * stays whole. Not raised for BreakVehicleWheel, a saved game's broken wheels or a wheel broken
 * already. Game thread. */
typedef struct EngineProtocolVehicleWheelBrokenEvent
{
    int32_t vehicleObjectId;
    void* vehicle;
    int32_t wheelObjectId;
    int32_t wheelIndex;  /* its index among the vehicle's wheels; -1: not found */
} EngineProtocolVehicleWheelBrokenEvent;

/* A vehicle part's health changed (since API 1.3), raised after it on the game thread. A part
 * (cabin, basket, gun, the chassis) has its own health and, apart from it, the breakable groups of
 * its model (vehicleparts.xml GroupsHealth: Main, Breakable1..14), each with its own health and the
 * visual state that health picks (GetVehiclePartGroups). Hit: VehiclePart::DamageGroup ran - a hit
 * on the part (the part's health was lowered just before it): the hit group's health went down by
 * the hit (its state may have changed) and it got a bullet hole; nothing changed when the hit
 * missed every group. Health: the part's own health was set (a repair raises every group's health
 * by the same and clears the bullet holes; damage lowers only the part's). Not raised for
 * SetVehiclePartGroups. The chassis' health is the vehicle's: a hit on a chassis raises Hit only.
 * A Hit carries the hit as the part took it (hit), which ReplayVehiclePartHit repeats on another
 * game's copy of the vehicle. */
typedef int32_t EngineProtocolVehiclePartHealthChange;
enum
{
    EngineProtocolVehiclePartHealthChange_Hit = 0,
    EngineProtocolVehiclePartHealthChange_Health = 1
};

/* A hit on a vehicle part as VehiclePart::DamageGroup takes it (since API 1.3): the hit vectors
 * of the damage (the hit's ray and point, in the part model's own space: the same spot on any copy
 * of the part, wherever its vehicle is), the health the hit group loses and the bullet hole's kind.
 * The hit group is the one the vectors hit. */
typedef struct EngineProtocolPartHit
{
    float hit[9];
    float amount;   /* the hit group's health it takes (0: only the bullet hole) */
    int32_t decal;  /* the bullet hole's kind (the damage's) */
} EngineProtocolPartHit;

typedef struct EngineProtocolVehiclePartHealthChangedEvent
{
    EngineProtocolVehiclePartHealthChange change;
    int32_t vehicleObjectId;  /* the vehicle the part is on; -1: none (a part in a storage, a trunk) */
    void* vehicle;
    int32_t partObjectId;
    void* part;
    const char* slotName;  /* the part's slot ("CHASSIS", "CABIN", a gun's); "" when unknown */
    /* Hit: what did the damage (e.g. the vehicle that fired; Vehicle::Damage's damage source); -1:
     * none or unknown (a boss's own damage, ReplayVehiclePartHit) */
    int32_t damageSourceObjectId;
    const EngineProtocolPartHit* hit;  /* Hit: the hit; null for Health */
} EngineProtocolVehiclePartHealthChangedEvent;

/* A breakable group of a vehicle part's model (GetVehiclePartGroups, SetVehiclePartGroups). */
typedef struct EngineProtocolPartGroup
{
    float health;
    float maximum;       /* its GroupsHealth value; read only */
    int32_t state;       /* the visual state it shows: 0 whole .. stateCount - 1 */
    int32_t stateCount;  /* read only; below 2: its state never changes */
} EngineProtocolPartGroup;

/* An object was put into a repository or taken out of one (since API 1.3): Obj::SetParent
 * Repository, when the repository it lies in changes. A town workshop's trucks for sale lie in its
 * "Vehicles" repository (cabins and baskets in "CabinsAndBaskets"), a trunk's items in the
 * vehicle's: such an object is kept for a window, not in the world. Raised after the change, on
 * the game thread. */
typedef struct EngineProtocolObjectRepositoryChangedEvent
{
    int32_t objectId;
    void* object;
    void* repository;          /* the one it lies in now; null: taken out (it lies in none) */
    void* previousRepository;  /* null: it lay in none */
} EngineProtocolObjectRepositoryChangedEvent;

/* An object became a part of another object or of none (since API 1.43): Obj::SetParent, when its parent id
 * changes. A vehicle's parent is its team: a script that moves a vehicle to another team (team:AddChild) raises
 * this for the vehicle. An object created with a parent raises it too, inside its creation (before ObjectCreated).
 * Raised after the change, on the game thread. */
typedef struct EngineProtocolObjectParentChangedEvent
{
    int32_t objectId;
    void* object;
    int32_t parentId;          /* its parent now; -1: none (a top object) */
    int32_t previousParentId;  /* -1: it had none */
} EngineProtocolObjectParentChangedEvent;

/* A ware of a town's shop changed by the game's own doing (since API 1.43): its stock regenerated (an article with
 * "AmountDynamic" gains or loses one every "RegenerationPeriod" seconds), or the shop made an article for a ware it
 * had none of (the first time that ware is priced or sold to it). Not raised for a trade (SellTownWares, the
 * shop window) nor for SetTownArticle. Raised after the change, on the game thread; GetTownArticles has it. */
typedef struct EngineProtocolTownArticleChangedEvent
{
    int32_t townObjectId;
    void* town;
    int32_t prototypeId;  /* the ware */
} EngineProtocolTownArticleChangedEvent;

/* What a RepositoryItemsChangeEvent changes. */
typedef int32_t EngineProtocolRepositoryItemsChangeKind;
enum
{
    EngineProtocolRepositoryItemsChangeKind_AddItems = 0,     /* items of a prototype into a vehicle's cargo */
    EngineProtocolRepositoryItemsChangeKind_RemoveItems = 1,  /* items of a prototype out of a repository */
    EngineProtocolRepositoryItemsChangeKind_AddObject = 2     /* an item object into a vehicle's cargo */
};

/* The scripts' changes of a trunk (since API 1.32): the Lua AddItemsToRepository of a vehicle or of the player
 * (Vehicle::AddItems: what has no room in the cargo goes into a box by the vehicle; also a wandering team's vehicle
 * given random wares), RemoveItemsFromRepository of a vehicle, of the player or of a GeomRepository (any
 * repository), and a vehicle's AddObjectToRepository (an item object made by the script, e.g. a gun with its
 * affixes; what has no room goes into a box by the vehicle). Before (Block: nothing changes, and the call returns
 * true, done, so the script goes on as when it is done; a blocked AddObject leaves the object where it is, in no
 * repository) and After, on the game thread. */
typedef struct EngineProtocolRepositoryItemsChangeEvent
{
    EngineProtocolWorkshopServiceStage stage;
    EngineProtocolRepositoryItemsChangeKind kind;
    void* vehicle;              /* AddItems, AddObject: the vehicle; RemoveItems: null */
    void* repository;           /* AddItems, AddObject: the vehicle's cargo (null: none); RemoveItems: the repository */
    const char* prototypeName;  /* AddItems, RemoveItems: the items' prototype; AddObject: "" */
    int32_t amount;             /* AddItems, RemoveItems: how many; AddObject: 1 */
    int32_t objectId;           /* AddObject: the item object (-1: none); else -1 */
    int32_t done;               /* After: what the call returned (nonzero: done); Before: 0 */
} EngineProtocolRepositoryItemsChangeEvent;

/* Quests (since API 1.3): data\gamedata\quests.xml's quests, each with its state in the game
 * (QuestStateManager's QuestState): whether it can be given, whether the player took it, whether it
 * is complete or failed, and when it was taken. A quest is known by its name (the same in every
 * game with the same data); its id is the QuestManager's index of that name. */
typedef int32_t EngineProtocolQuestCompleteStatus;
enum
{
    EngineProtocolQuestCompleteStatus_NotComplete = 0,
    EngineProtocolQuestCompleteStatus_Complete = 1,
    EngineProtocolQuestCompleteStatus_Failed = 2
};

typedef struct EngineProtocolQuestState
{
    int32_t questId;
    const char* questName;  /* the engine's text; SetQuestState: the quest to set */
    int32_t canBeGiven;     /* nonzero: it may be given (Lua CanQuestBeGiven) */
    int32_t taken;          /* nonzero: the player took it (Lua IsQuestTaken) */
    EngineProtocolQuestCompleteStatus completeStatus;
    int64_t takeTime;       /* the game time (GetGameTime) it was taken at; 0: never */
} EngineProtocolQuestState;

/* A quest's state changed in the game (since API 1.3), on the game thread, before the game's own
 * reaction to the change runs - the quest's Lua script (OnTake, OnComplete / OnFail,
 * OnCanBeGiven) and its line in the quest log - so the changes that script makes follow as their
 * own events:
 *  - Taken: the player took it (Lua TakeQuest, a dialog's answer);
 *  - CompleteStatus: it became complete or failed (Lua CompleteQuest / FailQuest, its subquests,
 *    its time ran out, an object it needs was destroyed);
 *  - CanBeGiven: it can be given now (its conditions are met);
 *  - Loaded: every quest's state was read at once (a saved game's load, a new game's start),
 *    after it; questId -1, questName "".
 * The API's SetQuestState raises none. */
typedef int32_t EngineProtocolQuestChangeKind;
enum
{
    EngineProtocolQuestChangeKind_Taken = 0,
    EngineProtocolQuestChangeKind_CompleteStatus = 1,
    EngineProtocolQuestChangeKind_CanBeGiven = 2,
    EngineProtocolQuestChangeKind_Loaded = 3
};

typedef struct EngineProtocolQuestStateChangedEvent
{
    EngineProtocolQuestChangeKind change;
    EngineProtocolQuestState state;  /* as it is now */
} EngineProtocolQuestStateChangedEvent;

/* Something is about to change a quest (since API 1.3), on the game thread: Lua TakeQuest,
 * CompleteQuest, CompleteQuestIfTaken, FailQuest, FailQuestIfTaken (level scripts, dialog answers,
 * quest scripts) and the engine's own calls of them (a quest fails when an object it needs is
 * destroyed), or a taken quest's time runs out (TimeOut). Block: nothing changes (no state, no
 * script, no quest log line, none of the quests that would have followed it). */
typedef int32_t EngineProtocolQuestAction;
enum
{
    EngineProtocolQuestAction_Take = 0,
    EngineProtocolQuestAction_Complete = 1,
    EngineProtocolQuestAction_CompleteIfTaken = 2,
    EngineProtocolQuestAction_Fail = 3,
    EngineProtocolQuestAction_FailIfTaken = 4,
    EngineProtocolQuestAction_TimeOut = 5
};

typedef struct EngineProtocolQuestChangeEvent
{
    EngineProtocolQuestAction action;
    int32_t questId;        /* -1: no quest of that name (the game logs an error and does nothing) */
    const char* questName;
} EngineProtocolQuestChangeEvent;

/* A quest's Lua script runs (since API 1.3): OnTake, OnComplete, OnFail or OnCanBeGiven of
 * quests.xml, after its quest's state changed, on the game thread: Before (Block: it does not
 * run) and After it ran (what it did in between - rewards - came as their own events). */
typedef struct EngineProtocolQuestScriptEvent
{
    const char* script;     /* a function's name or a chunk of Lua */
    const char* chunkName;  /* e.g. "TAKE_<quest>", "CHANGE_COMPLETE_STATUS_<quest>", "CAN_BE_GIVEN_<quest>" */
    EngineProtocolWorkshopServiceStage stage;  /* Before or After (appended: a listener built before it knows Before only) */
} EngineProtocolQuestScriptEvent;

typedef int32_t EngineProtocolQuestItemAction;
enum
{
    EngineProtocolQuestItemAction_Add = 0,
    EngineProtocolQuestItemAction_Remove = 1
};

/* The player's quest items change (since API 1.3): Lua g_Player:AddQuestItem / RemoveQuestItem
 * (a quest item: an item prototype with a "QUEST_ITEM" resource, kept by name in a list of its
 * own, not in the trunk), also while a saved game's player is loaded, on the game thread. Before
 * (stage Before; block: nothing changes, the caller is told it worked), then after (stage After,
 * done nonzero when the list changed). */
typedef struct EngineProtocolQuestItemChangeEvent
{
    EngineProtocolQuestItemAction action;
    const char* prototypeName;
    EngineProtocolWorkshopServiceStage stage;
    int32_t done;  /* After: nonzero when the list changed (an unknown prototype, an item to remove
                    * that is not there: zero) */
} EngineProtocolQuestItemChangeEvent;

/* An npc's spoken count was set (since API 1.3): Lua npc:SetSpokenCount(n), what the dialogs'
 * scripts use to know an npc was talked to (GetSpokenCount in their conditions), on the game
 * thread. */
typedef struct EngineProtocolNpcSpokenCountChangedEvent
{
    int32_t npcObjectId;
    int32_t spokenCount;  /* as it is now */
} EngineProtocolNpcSpokenCountChangedEvent;

/* A trigger's variable was set (since API 1.3): Lua trigger:SetVar(name, value); the scripts'
 * SetVar (data\scripts\server.lua) keeps the story's on the trigger "GlobalVar". Read the value
 * with GetTriggerVariables. Game thread. */
typedef struct EngineProtocolTriggerVariableChangedEvent
{
    int32_t triggerObjectId;
    const char* variableName;
} EngineProtocolTriggerVariableChangedEvent;

typedef int32_t EngineProtocolMapKnowledgeKind;
enum
{
    EngineProtocolMapKnowledgeKind_KnownLevel = 0,  /* a level becomes known on the map */
    EngineProtocolMapKnowledgeKind_Circle = 1,      /* values: the origin's x, y, z, the radius */
    EngineProtocolMapKnowledgeKind_Rect = 2         /* values: x0, y0, width, height */
};

/* The map learned something (since API 1.3), after the game drew it: Lua LevelInfoManager:
 * AddKnownLevel(level), AddVisibilityCircleForLevel(level, origin, radius) (dialoghelpers.lua
 * ShowCircleOnMinimap, server.lua ShowCircleOnMinimapByName, the quests' and dialogs' scripts) or
 * AddVisibilityRectForLevel(level, x0, y0, width, height), on the game thread. */
typedef struct EngineProtocolMapKnowledgeAddedEvent
{
    EngineProtocolMapKnowledgeKind kind;
    const char* levelName;
    float values[4];
} EngineProtocolMapKnowledgeAddedEvent;

typedef int32_t EngineProtocolJournalEntryKind;
enum
{
    EngineProtocolJournalEntryKind_History = 0,  /* textId: the history's text (data\if\strings) */
    EngineProtocolJournalEntryKind_Book = 1      /* textId: the book's name, bookTextId: its text */
};

/* An entry is about to be added to the journal (since API 1.3): Lua Journal:AddHistory(textId,
 * time) (dialoghelpers.lua AddHistory) or Journal:AddBook(nameId, textId) (AddBook, once per
 * book), on the game thread. Block: it is not added. */
typedef struct EngineProtocolJournalEntryEvent
{
    EngineProtocolJournalEntryKind kind;
    const char* textId;
    const char* bookTextId;  /* Book; "" for a history */
} EngineProtocolJournalEntryEvent;

/* A gun was reloaded (since API 1.3): Gun::Reload - the player's reload key (every gun of the
 * player's truck), a CompoundGun's reload (each of its guns). Raised after it, on the game thread.
 * started: nonzero when the call reloaded the gun - its recharging started (the charge fills
 * once the gun's recharging time has passed) or, for a gun whose charge refills at once, the
 * charge was filled; zero when it did nothing (a full charge, already recharging, an empty pool).
 * The API's ReloadGun raises none. */
typedef struct EngineProtocolGunReloadEvent
{
    int32_t objectId;
    void* gun;
    int32_t started;
} EngineProtocolGunReloadEvent;

/* The sides' relationships (since API 1.3): the relationship manager keeps a tolerance, a float
 * from 0 to 3, for every pair of sides (belongs, data\gamedata\relationship.xml: 1000 .. 1200,
 * the player's 1100); a pair has one tolerance, whichever side is first. GetRelationship turns it
 * into enemy, neutral or ally. */
typedef int32_t EngineProtocolToleranceChangeKind;
enum
{
    EngineProtocolToleranceChangeKind_Set = 0,       /* Lua SetTolerance, the engine's own calls; value: the tolerance */
    EngineProtocolToleranceChangeKind_Increase = 1,  /* Lua IncTolerance, the player's vehicle (or one given to
                                                      * SetVehicleAngersSides) hurting another side's object;
                                                      * value: the amount added (kept from 0 to 3) */
    EngineProtocolToleranceChangeKind_Loaded = 2     /* every tolerance was read: relationship.xml at a level's
                                                      * start, a saved game; After only, belongs -1 */
};

/* A pair's tolerance is about to change (Before) and has changed (After), on the game thread.
 * Block (Before): it does not change. The API's SetTolerance raises none. */
typedef struct EngineProtocolToleranceChangeEvent
{
    EngineProtocolToleranceChangeKind kind;
    EngineProtocolWorkshopServiceStage stage;
    int32_t belong1;
    int32_t belong2;
    float value;
    float tolerance;  /* After: the pair's tolerance now (Loaded: 0) */
} EngineProtocolToleranceChangeEvent;

/* Talks with npcs (since API 1.3): TalkWithNpcDlg, the window of a town's bar or a location's
 * npcs that turns into the conversation with one of them. */
typedef int32_t EngineProtocolNpcTalkOrigin;
enum
{
    EngineProtocolNpcTalkOrigin_Click = 0,    /* the player clicked the npc's button */
    EngineProtocolNpcTalkOrigin_Script = 1,   /* Lua TalkWithNpcDlg:Show (dialoghelpers.lua StartConversation:
                                               * the level's scripts, cutscenes) */
    EngineProtocolNpcTalkOrigin_Continue = 2  /* the conversation went on with another npc (a talk is open) */
};

/* A talk with an npc is about to start (Before) and has started or not (After), on the game
 * thread. Block (Before): it does not start (the window stays as it was: a clicked button does
 * nothing). The API's TalkWithNpc raises none. */
typedef struct EngineProtocolNpcTalkStartEvent
{
    EngineProtocolWorkshopServiceStage stage;
    EngineProtocolNpcTalkOrigin origin;
    int32_t npcObjectId;
    int32_t started;  /* After: nonzero when the talk started (zero: no such npc, the window not shown) */
} EngineProtocolNpcTalkStartEvent;

/* A talk with an npc ended (the conversation's end, Lua TalkWithNpcDlg:Hide), after it, on the
 * game thread. */
typedef struct EngineProtocolNpcTalkEndEvent
{
    int32_t npcObjectId;
    int32_t leaveTown;  /* nonzero: the player leaves the town with it */
} EngineProtocolNpcTalkEndEvent;

/* A conversation runs a reply's result (since API 1.3): the scriptResult of the npc's line as it
 * shows, of the player's reply as the player picks it (data\if\diz\DialogsGlobal.xml and
 * DynamicDialogsGlobal.xml), with GetCurNpc() the npc; Before it runs (Block: it does not) and
 * After, on the game thread. Every line and pick, also one without a script (script empty): they
 * come in the conversation's order. The API's RunNpcScript raises none. */
typedef struct EngineProtocolDialogReplyEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t npcObjectId;     /* -1: none */
    const char* replyName;   /* never null */
    const char* script;      /* never null, empty: none */
    int32_t playerReply;     /* nonzero: the player's reply (role "PLAYER"), zero: the npc's line ("NPC") */
    int32_t succeeded;       /* After: nonzero when it ran without an error (zero: logged by the game) */
} EngineProtocolDialogReplyEvent;

/* The player clicked a reply in the conversation's list (since API 1.3), Before the conversation
 * takes it (Block: the click does nothing, the list stays) and After (its result ran, the npc
 * answered), on the game thread. The API's PickDialogReply raises none. */
typedef struct EngineProtocolDialogPickEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t npcObjectId;     /* -1: none */
    const char* replyName;   /* never null */
} EngineProtocolDialogPickEvent;

/* The conversation's npc text changed (since API 1.3): the npc said a line (its hello line, its
 * answer to a pick), which became the whole text of the conversation's npc text box (the box shows
 * the npc's current line only), its result ran and the player's replies to it are listed. Not
 * raised when the line ended the conversation. On the game thread. A listener may change the shown
 * text (textWindow: an EngineWindow, GetText / SetText), e.g. add a line under the npc's. */
typedef struct EngineProtocolDialogMessageChangedEvent
{
    int32_t npcObjectId;     /* -1: none */
    const char* replyName;   /* the npc's line (a name of the dialogs' files); never null */
    void* textWindow;        /* the npc text box (GetDialogWindow NpcText) */
} EngineProtocolDialogMessageChangedEvent;

/* The mouse entered or left a line of the conversation's replies' list (since API 1.3), before the
 * line shows it: entered, its text takes the game's hover colour; left, its own colour again.
 * Block: the line stays as it is (neither its colour nor its hovered state change). On the game
 * thread. HighlightDialogReply raises none. */
typedef struct EngineProtocolDialogReplyHoverEvent
{
    int32_t npcObjectId;     /* -1: none */
    const char* replyName;   /* the line's reply (a name of the dialogs' files); never null, "": none */
    int32_t index;           /* the line's place in the list, from 0 (its number shown minus 1) */
    int32_t entered;         /* nonzero: the mouse entered it, zero: it left */
} EngineProtocolDialogReplyHoverEvent;

/* A number key picks a line of the conversation's replies' list (since API 1.3): the keys 1 .. 0
 * pick the lines 0 .. 9, as a click on the line does (a click raises none). Before the pick, on the
 * game thread. Block: nothing is picked (the key does nothing else either). */
typedef struct EngineProtocolDialogReplyKeyEvent
{
    int32_t npcObjectId;     /* -1: none */
    const char* replyName;   /* the line's reply (a name of the dialogs' files); never null, "": none */
    int32_t index;           /* the line's place in the list, from 0 */
} EngineProtocolDialogReplyKeyEvent;

/* A money window wrote the player's money into its value box (since API 1.3): IW_WND_PLAYER_MONEY,
 * or IW_WND_PLAYER_MONEY_IN_NPC_DIALOG under a talk's replies - when it is shown and when the money
 * changes. After it, on the game thread: a listener may change the shown text (valueWindow: an
 * EngineWindow, GetText / SetText), until the window's next refresh writes the money again. */
typedef struct EngineProtocolMoneyWindowRefreshedEvent
{
    int32_t windowId;        /* the money window's id in the UI manager (see GetUiWindowId) */
    void* valueWindow;       /* its child wndValue, whose text is the money */
} EngineProtocolMoneyWindowRefreshedEvent;

/* The parts of the open conversation (GetDialogWindow). */
typedef enum EngineProtocolDialogWindow
{
    EngineProtocolDialogWindow_Conversation = 0,  /* the conversation window (in the talk window) */
    EngineProtocolDialogWindow_NpcText = 1,       /* its npc text box: the npc's current line */
    EngineProtocolDialogWindow_Replies = 2        /* its replies' list: a child window per line */
} EngineProtocolDialogWindow;

/* The player's money changes (since API 1.3): the Player's AddMoney - Lua g_Player:AddMoney (the
 * dialogs' and quests' rewards and payments: dialoghelpers.lua AddPlayerMoney), the shops' and
 * workshops' deals - Before (Block: it does not change) and After, on the game thread. */
typedef struct EngineProtocolPlayerMoneyChangeEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t amount;  /* added; below 0: taken (the money never goes below 0) */
    int32_t money;   /* Before: the money before; After: the money now */
} EngineProtocolPlayerMoneyChangeEvent;

/* A script shows a message box (since API 1.3): Lua ShowMsgBox (dialoghelpers.lua SpawnMessageBox:
 * the level's scripts' travel prompts and notices), a message of data\if\msgs by id, shown as a
 * modal dialog; the script waits for its answer. Before it shows (Block: it does not, the script
 * gets result at once) and After (the answer), on the game thread. */
typedef struct EngineProtocolMessageBoxEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t messageId;
    int32_t pause;   /* nonzero: the game pauses while it shows */
    int32_t result;  /* Before: what the script gets when a listener blocks (2 unless a listener
                      * sets it); After: the answer - 1 yes / ok, 2 no, 3 cancel, -1 no such message */
    /* nonzero (since API 1.38): a trigger's script that can pause here (SetScriptPausing): Before blocked with result
     * EngineProtocolMessageBoxResult_Pause pauses it (TriggerScriptFinishedEvent pausedScript), the box not shown */
    int32_t pausable;
} EngineProtocolMessageBoxEvent;

/* MessageBoxEvent's result that pauses a pausable script at its box (since API 1.38) */
enum
{
    EngineProtocolMessageBoxResult_Pause = -3
};

/* A town's job (a dynamic quest: an object of the object table, class DynamicQuest*): what
 * GetDynamicQuests reads. */
typedef int32_t EngineProtocolDynamicQuestStatus;
enum
{
    EngineProtocolDynamicQuestStatus_NotTaken = 0,
    EngineProtocolDynamicQuestStatus_Taken = 1,
    EngineProtocolDynamicQuestStatus_Done = 2,
    EngineProtocolDynamicQuestStatus_Failed = 3,
    EngineProtocolDynamicQuestStatus_Removed = 4  /* the object leaves the game with this change */
};

typedef struct EngineProtocolDynamicQuest
{
    int32_t questId;                          /* its object id */
    int32_t type;                             /* what CreateDynamicQuest makes it with; -1: not known */
    const char* className;                    /* "DynamicQuestHunt", "DynamicQuestReach", ...; never null */
    EngineProtocolDynamicQuestStatus status;
    int32_t hirerId;                          /* the town that gives it (-1: none) */
    int32_t targetId;                         /* what it is about: a town to reach, a vehicle to destroy, ... */
    int32_t reward;                           /* money */
} EngineProtocolDynamicQuest;

/* A town's job changes its status (since API 1.3): taken (Lua quest:Take(), a dialog's "yes"),
 * done, failed or removed by its own update, or by the API's SetDynamicQuestStatus; Before
 * (Block: it keeps its status, nothing of the change happens: no reward, no taken job's start)
 * and After, on the game thread. A change may run others inside it (the peace job is done as it
 * is taken). Pays: the done change gives the player the reward (PlayerMoneyChangeEvent inside). */
typedef struct EngineProtocolDynamicQuestStatusEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t questId;
    EngineProtocolDynamicQuestStatus oldStatus;
    EngineProtocolDynamicQuestStatus newStatus;
} EngineProtocolDynamicQuestStatusEvent;

/* A town's job is made (since API 1.3): a town makes one now and then, a dialog's script, the
 * API's CreateDynamicQuest; Before (Block: none is made) and After (questId: the new job, -1 when
 * the game could not make it), on the game thread. */
typedef struct EngineProtocolDynamicQuestCreateEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t type;      /* CreateDynamicQuest's type */
    int32_t targetId;
    int32_t hirerId;
    int32_t questId;   /* After: the new job's object id, -1: none */
} EngineProtocolDynamicQuestCreateEvent;

/* A hunt job's time is over (since API 1.3): it is done (DynamicQuestStatusEvent inside) and pays
 * its reward once more for each counted kill but the first (PlayerMoneyChangeEvent inside); Before
 * (Block: nothing happens, it asks again at its next update) and After, on the game thread. */
typedef struct EngineProtocolDynamicQuestFinishEvent
{
    EngineProtocolWorkshopServiceStage stage;
    int32_t questId;
} EngineProtocolDynamicQuestFinishEvent;

/* A cinematic (since API 1.3): a scene of the story (a level's script starts it) or a town's entry /
 * exit drive (townCinematic). Started: its camera path starts playing (server.lua StartCinematic,
 * Town::StartEntryCinematic). SkipAsked: the player pressed the skip key (Esc, IM_CINEMATIC_SKIP,
 * bound in cinematics only) - Block: it goes on as if nothing was pressed; else it ends at once,
 * skipped. Skipped / Ended: GE_SKIP_CINEMATIC / GE_END_CINEMATIC were raised (skipped, or ended by
 * itself) and the triggers waiting for them ran. EndHeld (since API 1.15): with SetCinematicEndHeld, the
 * cinematic has played all of it: its last camera item would end now (its time up, no line queued or
 * shown) and the hold keeps it. On the game thread. SkipCinematic skips without SkipAsked. */
typedef int32_t EngineProtocolCinematicStage;
enum
{
    EngineProtocolCinematicStage_SkipAsked = 0,
    EngineProtocolCinematicStage_Skipped = 1,
    EngineProtocolCinematicStage_Ended = 2,
    EngineProtocolCinematicStage_Started = 3,
    EngineProtocolCinematicStage_EndHeld = 4
};

/* What a script's call does to the cinematic (ScriptCinematicEvent). */
typedef int32_t EngineProtocolScriptCinematicKind;
enum
{
    EngineProtocolScriptCinematicKind_Item = 0,      /* the camera's Play or FlyAround: a camera item queued (Fly, FlyAround) */
    EngineProtocolScriptCinematicKind_Start = 1,     /* the camera's Lua StartCinematic: the next queued item plays */
    EngineProtocolScriptCinematicKind_Update = 2,    /* Lua UpdateCinematic(dt): the cinematic stepped */
    EngineProtocolScriptCinematicKind_GameMode = 3,  /* Lua ChangeMode: the game mode (GS_CINEMATIC: the world's cinematic update) */
    EngineProtocolScriptCinematicKind_Line = 4       /* CinemaPanel:AddMessage: a line queued on the cinema panel */
};

/* A call that plays a cinematic is about to be done (since API 1.38): a script's (Item also a town's entry / exit
 * drive). Block: nothing happens, the script goes on. An Item tells the item as the camera queues it: its time, its
 * fade-in and fade-out times (the engine's FadeTime of its phases 1 and 3: 0 without its fade) and whether it waits
 * at its end instead of ending by its time (SetWaitWhenStop). A Line its id (GetCinematicLine) and its delay after
 * the line before. See [cinematic] in the engine data for how the engine times them. Game thread. */
typedef struct EngineProtocolScriptCinematicEvent
{
    EngineProtocolScriptCinematicKind kind;
    float time;            /* Item: its play time, seconds; Line: its delay, seconds */
    float fadeInTime;      /* Item */
    float fadeOutTime;     /* Item */
    int32_t waitWhenStop;  /* Item: nonzero, it waits at its end */
    int32_t lineId;        /* Line */
} EngineProtocolScriptCinematicEvent;

typedef struct EngineProtocolCinematicEvent
{
    EngineProtocolCinematicStage stage;
    int32_t townCinematic;  /* nonzero: a town's entry / exit drive (Town::StartEntryCinematic) */
} EngineProtocolCinematicEvent;

/* The engine's value of a trigger variable (AIParam): its type and, by type, its number(s) or text. */
typedef int32_t EngineProtocolVariableType;
enum
{
    EngineProtocolVariableType_Undefined = 0,
    EngineProtocolVariableType_Vector = 1,
    EngineProtocolVariableType_Quaternion = 2,
    EngineProtocolVariableType_Id = 3,
    EngineProtocolVariableType_Float = 4,
    EngineProtocolVariableType_String = 5,
    EngineProtocolVariableType_IdList = 6,
    EngineProtocolVariableType_StringList = 7,
    EngineProtocolVariableType_Range = 8
};

typedef struct EngineProtocolTriggerVariable
{
    const char* name;
    EngineProtocolVariableType type;
    float values[4];   /* Float: values[0]; Vector: 0..2; Quaternion: 0..3 */
    int32_t id;        /* Id */
    const char* text;  /* String ("" for the other types) */
} EngineProtocolTriggerVariable;

typedef EngineProtocolEventResult(ENGINE_PROTOCOL_CALL* EngineProtocolListenerFunction)(void* context, void* event);

/* ---- engine data ------------------------------------------------------------------------- */

/* Field offsets of the running game build (from its engine data file). Deprecated: the SDK reads the engine's classes
 * through the engine types (their layout compiled in, checked against engine-protocol.dll's by engineTypesHash) and
 * reads only a few of these (global variables' addresses, a few window ids); every field stays in its place and
 * filled, for an extension built against an older API. New offsets go into the engine types, not here. */
typedef struct EngineProtocolLayouts
{
    /* every object (Obj) */
    uint32_t objectId;
    uint32_t objectName;              /* pointer to its name */
    uint32_t objectLastDamageSource;  /* int32 id, -1: nothing */

    /* run-time class information: object function table -> "get class" function; class
     * descriptor -> pointer to its name / "get parent class" function */
    uint32_t classGetClassFunction;
    uint32_t classDescriptorName;
    uint32_t classDescriptorParentFunction;

    /* node links of the engine's std::map */
    uint32_t treeNodeLeft;
    uint32_t treeNodeParent;
    uint32_t treeNodeRight;

    /* Vehicle */
    uint32_t vehicleThrottle;           /* float */
    uint32_t vehicleBrake;              /* float */
    uint32_t vehicleEffectiveThrottle;  /* float */
    uint32_t vehicleDriveDirection;     /* float */
    uint32_t vehicleScriptThrottle;     /* byte */
    uint32_t vehicleParkingBrake;       /* byte */
    uint32_t vehicleSteer;              /* float */
    uint32_t vehicleAimPoint;           /* 3 floats */
    uint32_t vehiclePlayerControlled;   /* byte */
    uint32_t vehicleRoute;              /* pointer */
    uint32_t vehicleCustomControl;      /* byte */
    uint32_t vehicleMoveStatus;         /* int32 */
    uint32_t vehicleParts;              /* pointer to the head node of the parts tree */
    uint32_t vehiclePartNodeObject;
    uint32_t vehiclePartNodeIsNil;

    /* Gun, CompoundGun */
    uint32_t gunFiring;              /* byte */
    uint32_t gunTimeSinceShot;       /* float */
    uint32_t gunSetFiringFunction;   /* function table -> bool __thiscall SetFiring(bool) */
    uint32_t compoundGuns;           /* pointer to the head node of its guns tree */
    uint32_t compoundGunNodeObject;
    uint32_t compoundGunNodeIsNil;

    /* Trigger */
    uint32_t triggerState;      /* int32: 0 waiting, 1 fired, 2 deactivated */
    uint32_t triggerHasScript;  /* byte */
    uint32_t triggerUpdated;    /* byte */

    /* since API 1.1 */
    uint32_t objectPrototypeId;             /* every object: int32 id of its prototype */
    uint32_t vehiclePrototypeCameraHeight;  /* a vehicle's prototype: float "CameraHeight" */

    /* since API 1.2 */
    uint32_t chassisHealth;  /* a vehicle's chassis (its "CHASSIS" part): float, the vehicle's health */

    /* since API 1.3: windows of the game's interface (Wnd and its subclasses) */
    uint32_t windowParent;              /* Wnd*, null for a top window */
    uint32_t windowFirstChild;          /* Wnd* */
    uint32_t windowNextSibling;         /* Wnd* */
    uint32_t windowCaption;             /* engine string (its char* first): the text it shows */
    uint32_t windowOrigin;              /* 4 floats: x, y, width, height, in its parent */
    uint32_t windowBaseOrigin;          /* 2 floats: x, y its animations start from */
    uint32_t windowCommandId;           /* int32: the "id" of its layout, what its commands carry */
    uint32_t windowId;                  /* int32: its id in the UI manager (top windows) */
    uint32_t windowSetCaptionFunction;  /* function table -> void __thiscall SetCaption(const string&) */
    uint32_t windowEnableFunction;      /* function table -> void __thiscall Enable(bool) */
    uint32_t listBoxItemsBegin;         /* StringsListBoxWnd: pointer to the first item (engine string first) */
    uint32_t listBoxItemsEnd;           /* pointer behind the last item */
    uint32_t listBoxItemSize;
    uint32_t listBoxSelection;          /* int32: the selected item, -1 for none */
    /* the application (the game's global object) */
    uint32_t applicationVariable;    /* address of the global pointer to the application */
    uint32_t applicationRootWindow;  /* application -> its root window (inside it): the parent of every shown top window */
    uint32_t applicationCinematic;   /* application -> the cinematic camera (Lua GetCinematic) */
    uint32_t cinematicPlaying;       /* cinematic -> int32, not 0 while a camera path plays (Lua InPlay) */
    uint32_t objectNotSaved;         /* object -> byte, not 0: left out when the game is saved */
    /* guns' ammunition */
    uint32_t gunShellsInCharge;  /* int32: shells left in the current charge (magazine) */
    uint32_t gunChargeSize;      /* int32: shells in a full charge */
    uint32_t gunShellsInPool;    /* int32: shells left for the next charges */
    /* a vehicle's chassis, like chassisHealth: floats */
    uint32_t chassisMaxHealth;
    uint32_t chassisFuel;
    uint32_t chassisMaxFuel;
    /* a vehicle's horn and headlights */
    uint32_t vehicleHorn;            /* byte: the horn sounds */
    uint32_t vehicleLightsState;     /* pointer to its lights state's int32 values */
    uint32_t lightsStateHeadlights;  /* int32 in them: headlightsOn or another value (off) */
    uint32_t headlightsOn;           /* the value, not an offset */
    /* windows: function table -> int __thiscall OnCommand(Wnd* sender, int id, int type, void* data) */
    uint32_t windowOnCommandFunction;
    /* the player's vehicle: int32 object id of the vehicle under the cursor (-1: none) */
    uint32_t vehicleCursorTarget;
    /* application -> the player's camera: float yaw and pitch, radians (the mouse turns them) */
    uint32_t applicationCameraYaw;
    uint32_t applicationCameraPitch;
    /* every object: int32 id of its parent object, -1 for a top object (a level's object) */
    uint32_t objectParentId;
    /* the objects the level's scripts create for buildings and effects: DummyObject -> engine
     * string (its char* first): its model; SgNodeObj -> engine string: its scene-graph node,
     * float: its scale */
    uint32_t dummyObjectModelName;
    uint32_t sgNodeObjectNodeName;
    uint32_t sgNodeObjectScale;
    /* BreakableObject (trees, fences, ...): int32 EngineProtocolBreakableState */
    uint32_t breakableObjectState;
    /* the radar: its user interface window id (not an offset); in it, bytes (0/1): it shows nav
     * points, vehicles, turrets, the nav points' distances; float: its scan radius, metres */
    uint32_t radarWindowId;
    uint32_t radarShowNavPoints;
    uint32_t radarShowVehicles;
    uint32_t radarShowTurrets;
    uint32_t radarShowDistances;
    uint32_t radarScanRadius;
    /* since API 1.3: a town (Town): int32 EngineProtocolTownGateState; its gate's scene node
     * (null: the town has no gate); float: seconds into the gate's animation; bytes (0/1): it lets
     * the player in (Lua SetOpenGateToPlayer), it is ruined (Lua SetRuined) */
    uint32_t townGateState;
    uint32_t townGateNode;
    uint32_t townGateTime;
    uint32_t townLetsPlayerIn;
    uint32_t townRuined;
    /* a vehicle's repositories (pointers, null until it has one): its cargo (the items it carries)
     * and its ground repository (the items of the chests near it while the player takes them); a
     * repository's items: a std::vector (begin, end) of 28-byte items (EngineRepository.h) */
    uint32_t vehicleCargoRepository;
    uint32_t vehicleGroundRepository;
    uint32_t repositoryItemsBegin;
    uint32_t repositoryItemsEnd;
    /* a repository's source chests (the ground's): a std::map by object id, its head node pointer */
    uint32_t repositoryChests;
    /* a prototype (EngineProtocolApi GetPrototype): engine string, its name (e.g. "someChest") */
    uint32_t prototypeName;
    /* a vehicle: int32, how its death ends it (EngineVehicle::DeathKind): 0 a wreck that loses
     * wheels and parts, 1 every part breaks off and it is removed (a new vehicle's), 2 a burnt
     * wreck; the killing hit's damage sets it, so a vehicle killed by its health alone is removed */
    uint32_t vehicleDeathKind;
    /* every object: Repository* it lies in, null for none (a trunk's items; a workshop's goods,
     * its trucks for sale in its "Vehicles" repository) */
    uint32_t objectParentRepository;
    /* an npc ("Npc", the level's dynamicscene.xml): int32, how often it was talked to (Lua
     * npc:GetSpokenCount / SetSpokenCount; set by the dialogs' scripts only) */
    uint32_t npcSpokenCount;
    /* a gun's recharging: int32 charge state (0 ready, 1 recharging: no shot until its recharging
     * time passes the prototype's, then the charge fills from the pool) and float the seconds it
     * has recharged so far */
    uint32_t gunChargeState;
    uint32_t gunRechargingTime;
    /* a chest (Chest): Repository*, the items in it (an item out on an inventory window's ground
     * keeps the chest as its parent id, and still after the "take" moved it into a trunk) */
    uint32_t chestRepository;
    /* a window: function table -> void __thiscall SetTextColor(uint32_t argb); uint32_t its text
     * colour (ARGB, the layout's textColor) */
    uint32_t windowSetTextColorFunction;
    uint32_t windowTextColor;
    /* a gun: float, rounds per minute (a shot needs gunTimeSinceShot >= 60 / it) */
    uint32_t gunFiringRate;
    /* the in-game menu's (Esc) window id (since API 1.3) */
    uint32_t gameMenuWindowId;
    /* the application: int32 x, then y - the game's mouse cursor in screen pixels from the
     * window's top left (what its windows take) */
    uint32_t applicationCursor;
    /* a window: uint32 flags, bit 0 shown by its own Show (a top window on the screen, a page or
     * dialog in its parent; a fixed child of a layout keeps 0 and shows with its parent) */
    uint32_t windowFlags;
    /* a window (since API 1.3): function table -> void __thiscall SetRect(const float rect[4],
     * bool alsoBase) (x, y, width, height in its parent; alsoBase: the layout position too); int32
     * the layout's wrap (0: its caption is one line, else broken into lines at its width) */
    uint32_t windowSetRectFunction;
    uint32_t windowWrap;
    /* a vehicle (since API 1.3): pointer to its physics body, null while its physics is off (beyond
     * the physics distance from the player's vehicle and the physics anchors) */
    uint32_t vehiclePhysicsBody;
    /* a scene-graph node (since API 1.3): 3 floats, its world position (e.g. a town's townGateNode) */
    uint32_t nodeWorldPosition;
    /* a vehicle (since API 1.3), bytes: god mode (it takes no damage at all) and immortal mode (it
     * takes damage but does not die) */
    uint32_t vehicleGodMode;
    uint32_t vehicleImmortalMode;
    /* a turret (class StaticAutoGun; since API 1.3): float its health and the minimum it dies at
     * (0); int32 the object id it aims at (-1: none) */
    uint32_t staticAutoGunHealth;
    uint32_t staticAutoGunHealthMinimum;
    uint32_t staticAutoGunTarget;
    /* a gun (since API 1.3): function table -> void __thiscall SetTarget(const float point[3],
     * float step) - turns it towards the point by what it turns in that step (GunTargetEvent) */
    uint32_t gunSetTargetFunction;

    /* since API 1.13 */
    uint32_t triggerCallObjectName;   /* engine string: the object of the last event that fired it */
    uint32_t locationPassageAddress;  /* engine string: "<map> <arrival>" of an exit */
    uint32_t locationExitLocation;    /* engine string: the exit of an arrival */

    /* since API 1.14: every object: int32 flags; the flag Remove sets there (not an offset) */
    uint32_t objectFlags;
    uint32_t objectRemovedFlag;

    /* since API 1.21: a vehicle: VehiclePart* the killing hit struck (written with vehicleDeathKind);
     * the death of a wreck takes that part off instead of burning it; null: no part singled out */
    uint32_t vehicleKillingHitPart;

    /* since API 1.28: a window's animations - its show and hide animation and the one playing (a copy), each a
     * record: a byte at its start (it has one), windowAnimationSkip (byte: it ends at once), windowAnimationKind
     * (int32; 0x11 none or ended), and the playing one's windowAnimationStart and windowAnimationEnd (2 floats) */
    uint32_t windowShowAnimation;
    uint32_t windowHideAnimation;
    uint32_t windowRunningAnimation;
    uint32_t windowAnimationSkip;
    uint32_t windowAnimationKind;
    uint32_t windowAnimationStart;
    uint32_t windowAnimationEnd;

    /* since API 1.28: every object: the flag Obj::SetDead sets in objectFlags (a vehicle's or a turret's death) */
    uint32_t objectDeadFlag;

    /* since API 1.29: a physics object's dead timer (byte: it runs; float: the seconds left - the game removes the
     * object when it runs out), a vehicle's time since its death (float) and the variable of a wreck's lifetime
     * (float: a dead vehicle is removed once its time since death is above it) */
    uint32_t physicObjDeadTimerOn;
    uint32_t physicObjDeadTimer;
    uint32_t vehicleTimeAfterDeath;
    uint32_t vehicleWreckLifetimeVariable;

    /* since API 1.29: a window's picture file name (engine string: its char* first) */
    uint32_t windowBackImage;

    /* since API 1.29: a trigger's events, a vector of records (event id: int32 at +0; the object's name, an engine
     * string, at triggerEventObjectName) */
    uint32_t triggerEventsBegin;
    uint32_t triggerEventsEnd;
    uint32_t triggerEventSize;
    uint32_t triggerEventObjectName;

    /* since API 1.29: a breakable object's Destroyable (int32: a loose or destroyed one is replaced by its broken
     * model); a broken model's (CompositeObj) members, a vector of object pointers, and its timer (byte: it runs; float:
     * the seconds left; byte: removed only while unseen) */
    uint32_t breakableObjectDestroyable;
    uint32_t compositeObjMembersBegin;
    uint32_t compositeObjMembersEnd;
    uint32_t compositeObjTimerOn;
    uint32_t compositeObjTimer;
    uint32_t compositeObjTimerUnseen;

    /* since API 1.29: a window's animation record's size (windowShowAnimation, windowHideAnimation) */
    uint32_t windowAnimationSize;

    /* since API 1.29: an infection zone's wait before it sends its gang and its timer counted up to it (floats, seconds) */
    uint32_t infectionZoneSpawnWait;
    uint32_t infectionZoneSpawnTimer;

    /* since API 1.29: the item tooltip (ItemInfoWnd): the game's own is the UI manager's window of this id; what it
     * shows (int32: 0 an item of a repository - a trunk, the ground, a shop -, 1 an item slot's) and that slot
     * (ItemWnd*); its lines' colours (ARGB: every line's, the name's, a warning's) */
    uint32_t itemInfoWindowId;
    uint32_t itemInfoItemKind;
    uint32_t itemInfoSlotWindow;
    uint32_t itemInfoTextColor;
    uint32_t itemInfoNameColor;
    uint32_t itemInfoWarningColor;

    /* since API 1.29: an item slot (VehiclePartWnd, GadgetWnd, RepositoryItemWnd): its state (int32; this value:
     * highlighted, it takes the item under the mouse), its object (int32 id, -1: none) and the pane of its highlight's
     * frame (engine string: its char* first) */
    uint32_t itemSlotState;
    uint32_t itemSlotStateSuitable;
    uint32_t itemSlotObjectId;
    uint32_t itemSlotHighlightPane;

    /* since API 1.38: a trigger's GE_TIME_PERIOD timeout (float seconds): while it waits, that event fires it again
     * every period */
    uint32_t triggerTimePeriod;
} EngineProtocolLayouts;

/* The Lua 5.0 C API inside hta.exe (compiled __fastcall), by its lua_* names. */
typedef struct EngineProtocolLuaApi
{
    void** stateVariable;  /* global variable holding the game's lua_State* */
    void* getTop;
    void* setTop;
    void* remove;
    void* insert;
    void* pushValue;
    void* type;
    void* isNumber;
    void* toNumber;
    void* toBoolean;
    void* toString;
    void* toUserData;
    void* pushNil;
    void* pushNumber;
    void* pushLengthString;
    void* pushClosure;
    void* pushBoolean;
    void* getTable;
    void* rawGet;
    void* rawGetInteger;
    void* newTable;
    void* setTable;
    void* rawSet;
    void* rawSetInteger;
    void* protectedCall;
} EngineProtocolLuaApi;

/* The devices of the player's gameplay input (SetGameplayInputEnabled, since API 1.3). */
typedef int32_t EngineProtocolGameplayInput;
enum
{
    EngineProtocolGameplayInput_Keyboard = 0,
    EngineProtocolGameplayInput_Mouse = 1
};

/* The player's actions (SetPlayerActionsBlocked, since API 1.3): bits. */
typedef int32_t EngineProtocolPlayerAction;
enum
{
    EngineProtocolPlayerAction_Drive = 1,     /* throttle, brake, hand brake, steering, back on the wheels, get unstuck */
    EngineProtocolPlayerAction_Fire = 2,      /* the guns: fire, reload */
    EngineProtocolPlayerAction_Inventory = 4  /* the inventory window's key, taking from chests */
};

/* The settings of an extension's page in the game's Options, "Extensions" tab (SetSettingsPage,
 * since API 1.3). Every value is an int32; it is kept per player profile in
 * data\profiles\<profile>\extensions\<extension>.toml. A title, label or choice "^id^" shows the
 * text of id (AddTexts), as a layout's caption does. */
typedef int32_t EngineProtocolSettingType;
enum
{
    EngineProtocolSetting_Toggle = 0, /* a check box: 0 off, 1 on */
    EngineProtocolSetting_Slider = 1, /* a slider: minimum .. maximum, in whole steps */
    EngineProtocolSetting_Choice = 2, /* a combo box: the index of one of choices */
    EngineProtocolSetting_Key = 3     /* a key: its DirectInput code (DIK_*, as KeyboardInputEvent's keyCode); 0 none */
};

typedef struct EngineProtocolSetting
{
    uint32_t size; /* sizeof(EngineProtocolSetting) */
    EngineProtocolSettingType type;
    const char* id;    /* its name in the settings file: letters, digits, '-', '_'; unique in the page */
    const char* label; /* the text shown for it */
    int32_t defaultValue;
    int32_t minimum; /* slider */
    int32_t maximum; /* slider */
    const char* const* choices; /* choice: choiceCount texts */
    int32_t choiceCount;
} EngineProtocolSetting;

/* A setting's value changed: the player changed it on the page (a key: with Apply), or another
 * profile came into use. Main thread. */
typedef void(ENGINE_PROTOCOL_CALL* EngineProtocolSettingChangedFunction)(void* context, const char* settingId,
                                                                         int32_t value);

/* ---- the API EngineProtocol hands to each extension --------------------------------------- */

typedef struct EngineProtocolExtension EngineProtocolExtension;  /* opaque: the calling extension */

/* A view of the world for SetCellsOnScreen (since API 1.49): its place, x and z in metres, its direction, the game's
 * camera yaw (radians: it looks along -sin(yaw), cos(yaw) in x and z), and the half angle it sees to either side. */
typedef struct EngineProtocolCameraView
{
    float x;
    float z;
    float yaw;
    float halfAngle;
} EngineProtocolCameraView;

typedef struct EngineProtocolApi
{
    uint32_t size;  /* sizeof(EngineProtocolApi) of the running EngineProtocol */
    uint16_t versionMajor;
    uint16_t versionMinor;
    const char* engineProtocolVersion;  /* e.g. "1.0.0" */
    const char* gameDataName;           /* the engine data file's name of the running build */
    const wchar_t* gameDirectory;       /* the folder of hta.exe */
    const EngineProtocolLayouts* layouts;
    const EngineProtocolLuaApi* lua;

    /* The extension's name and its folder data\extensions\<name> (created). */
    const char*(ENGINE_PROTOCOL_CALL* GetExtensionName)(const EngineProtocolExtension* self);
    const wchar_t*(ENGINE_PROTOCOL_CALL* GetExtensionDataDirectory)(const EngineProtocolExtension* self);

    /* function(context, event) is called for every event of that type, after the listeners of
     * extensions loaded earlier. The engine function behind it is patched with the first
     * listener. Returns the listener's id, 0 when the event is not available in this game build
     * (written to engine-protocol.log). Any thread. */
    int32_t(ENGINE_PROTOCOL_CALL* AddListener)(EngineProtocolExtension* self, EngineProtocolEventType eventType,
                                               EngineProtocolListenerFunction function, void* context);
    void(ENGINE_PROTOCOL_CALL* RemoveListener)(int32_t listenerId);

    /* A tool (a feature with one owner, e.g. "imgui" or "game-window-cursor") is claimed by one
     * extension at a time: nonzero when this one got it. */
    int32_t(ENGINE_PROTOCOL_CALL* ClaimTool)(EngineProtocolExtension* self, const char* toolName);
    void(ENGINE_PROTOCOL_CALL* ReleaseTool)(EngineProtocolExtension* self, const char* toolName);

    /* The object with this id, checked like the engine's GetEntityByID; null when there is none.
     * Any thread. */
    void*(ENGINE_PROTOCOL_CALL* FindObject)(int32_t objectId);

    /* The class descriptor of the objects a prototype creates (CreateNewObject's prototypeId);
     * null for an unknown id. Any thread. */
    const void*(ENGINE_PROTOCOL_CALL* GetPrototypeClass)(int32_t prototypeId);

    /* since API 1.1: the prototype (PrototypeInfo) with this id, holding everything it inherits;
     * null for an unknown id. Any thread. */
    const void*(ENGINE_PROTOCOL_CALL* GetPrototype)(int32_t prototypeId);

    /* since API 1.3: the game's interface (data\if). Windows are the engine's (Wnd and its
     * subclasses: ModalWnd, ButtonWnd, EditWnd, StringsListBoxWnd, ...); main thread only. */

    /* The window the UI manager has under this id (uiwindows.xml's, or one AddUiWindow
     * registered); null when there is none. */
    void*(ENGINE_PROTOCOL_CALL* GetUiWindow)(int32_t windowId);
    /* The id of a window of uiwindows.xml by its name, e.g. "IW_WND_MAINMENU"; -1 if unknown. */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiWindowId)(const char* windowName);
    /* A new window of className (e.g. "ModalWnd", "ButtonWnd") loaded from a layout file in the
     * format of data\if\dialogs\*.xml (<Prefabs><Node class="..."> with child Nodes), whose
     * top Node has that class. A path relative to the game folder; "": no layout, the window as its
     * class's constructor makes it (as the game makes its item tooltip). Null when it cannot be
     * created (written to engine-protocol.log). Hand it to AddUiWindow (a dialog) or
     * AddUiChildWindow (a part of another window), which then own it. */
    void*(ENGINE_PROTOCOL_CALL* CreateUiWindow)(const char* className, const char* layoutFile);
    /* Registers a top window (a dialog) with the UI manager: its new id, -1 on failure. */
    int32_t(ENGINE_PROTOCOL_CALL* AddUiWindow)(void* window);
    /* Shows (a ModalWnd as a modal dialog) or hides the UI manager's window. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetUiWindowVisible)(int32_t windowId, int32_t visible);
    /* Adds child as the last child of parent (it sends its commands to parent). Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* AddUiChildWindow)(void* parent, void* child);
    /* StringsListBoxWnd: appends a line, returns its index (-1 on failure); removes every line. */
    int32_t(ENGINE_PROTOCOL_CALL* AddUiListBoxItem)(void* listBox, const char* text);
    void(ENGINE_PROTOCOL_CALL* ClearUiListBox)(void* listBox);

    /* Loads a level by its name (data\maps\<name>, what the console's /map does: a fresh level,
     * the one before unloaded, LevelLoaded follows) at the start of the next frame, outside any
     * engine update. 1 when it was queued (a later call before then replaces the name). */
    int32_t(ENGINE_PROTOCOL_CALL* LoadLevel)(const char* levelName);
    /* Makes child (a direct child of parent) parent's first child, which is drawn over its
     * siblings: AddUiChildWindow adds a child last, under the ones there (e.g. under a
     * background that covers the whole window). Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* MoveUiChildWindowToFront)(void* parent, void* child);

    /* Files (the engine's file system, which every file the game reads goes through, its
     * textures too): whenever the engine opens name for reading, it opens replacement instead
     * (both relative to the game folder, any case, '\' or '/'; e.g. a changed copy of a game
     * picture in the extension's folder), or name itself when replacement cannot be opened. A
     * null or empty replacement removes the redirect. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* RedirectGameFile)(const char* name, const char* replacement);

    /* Turns a vehicle's headlights on or off (Vehicle::SetHeadlights, what the player's lights
     * key does) without a VehicleHeadlightsEvent. The engine sets the lights of every vehicle
     * that is not the player's each frame (night or day): block that event to keep them. */
    void(ENGINE_PROTOCOL_CALL* SetVehicleHeadlights)(void* vehicle, int32_t on);
    /* Starts or stops a vehicle's horn (Vehicle::SetHorn, what the player's horn button does)
     * without a VehicleHornEvent; it sounds until it is stopped. */
    void(ENGINE_PROTOCOL_CALL* SetVehicleHorn)(void* vehicle, int32_t on);

    /* The game time (the object container's clock) in milliseconds, in months of 31 days:
     * ((((year * 12 + month) * 31 + day - 32) * 24 + hour) * 60 + minute) * 60000 + the
     * milliseconds of the minute (Lua GetGameTime shows hour, minute, day, month, year). The
     * level's update advances it (game time multiplier, not in cinematics). -1: none. Other
     * changes raise GameTimeChangedEvent. */
    int64_t(ENGINE_PROTOCOL_CALL* GetGameTime)(void);
    /* Moves the game time there, as if that time had passed, and shows that time's light (the
     * weather applied again, Lua UpdateWeather: the part of the day is picked again). Raises no
     * GameTimeChangedEvent. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetGameTime)(int64_t milliseconds);
    /* The weather in use: its index in the list of data\Weather.xml's weathers, as Lua
     * SetWeather takes it (the same in every game with the same data); -1 when there is none
     * (no level). GetWeatherCount: how many there are. */
    int32_t(ENGINE_PROTOCOL_CALL* GetWeather)(void);
    int32_t(ENGINE_PROTOCOL_CALL* GetWeatherCount)(void);
    /* Puts the weather at this index in use and shows it, as Lua SetWeather does. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetWeather)(int32_t weather);

    /* The name of the player profile in use (data\profiles\<name>, the main menu's Change
     * Profile); "" when there is none. The engine's text: copy it, it changes with the profile. */
    const char*(ENGINE_PROTOCOL_CALL* GetProfileName)(void);
    /* The name the game shows for objects of this object name (the target info under the
     * cursor: "<name> (<side>)"), as data\maps\<level>\object_names.xml's FullName does it;
     * "" gives them the game's own back (their prototype's name). Game thread. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetObjectFullName)(const char* objectName, const char* fullName);

    /* Leaves the level for the main menu, as the in-game menu's "Quit to Main Menu" does once
     * the player said yes (without asking); the game does it in its next frames. Nonzero: asked. */
    int32_t(ENGINE_PROTOCOL_CALL* QuitToMainMenu)(void);

    /* The ids of the objects in the object table (every object of the level, children too), up
     * to capacity of them into ids (may be null with 0); returns how many there are, which may be
     * more than capacity. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetObjectIds)(int32_t* ids, int32_t capacity);

    /* The driving camera follows the vehicle with this id instead of the player's (e.g. a
     * teammate's while the player's is destroyed); the player's controls still drive the
     * player's own. -1 gives the player's back, and so does the vehicle's end. Nonzero: done
     * (zero: not a vehicle, or not available in this game build). */
    int32_t(ENGINE_PROTOCOL_CALL* SetCameraVehicle)(int32_t objectId);

    /* 0: the game does not stop its world (physics, AI, triggers, game time) behind the Esc
     * menu, the inventory, journal and town panel, talks with NPCs, script message boxes and F8,
     * and a pause that is on ends now. Nonzero: it pauses as the game always did (from the next
     * window that pauses). Nonzero result: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetPauseAllowed)(int32_t allowed);

    /* Sets a breakable object's state (BreakableObject::SetState, as a hit or a script does it:
     * Loose starts its physics body, Destroyed shows its broken model) without a
     * BreakableObjectStateEvent. Nonzero: done (zero: not a breakable object). */
    int32_t(ENGINE_PROTOCOL_CALL* SetBreakableObjectState)(void* object, int32_t state);

    /* Writes the engine data's [test-patches] entry name (e.g. "pump-never-wait") over the
     * game's code: test aids, the executable's file left as it is. Nonzero: done (or
     * done already); zero: no such entry, or the code there differs (logged). */
    int32_t(ENGINE_PROTOCOL_CALL* ApplyTestPatch)(const char* name);

    /* Closes the game's single-instance mutex, so another game can start on this PC (it exits
     * at once while the mutex exists). Nonzero: done (zero: not in this game build). */
    int32_t(ENGINE_PROTOCOL_CALL* ReleaseSingleInstanceMutex)(void);

    /* The id of the vehicle or static gun under the cursor (the ray from the player's camera, a
     * wheel counted as its vehicle), as the player vehicle's aiming picks it - the player's own
     * vehicle too. -1: nothing, or not in the game (a menu, a cinematic). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetCursorObjectId)(void);
    /* The target info (name, health and distance of what the player aims at) shows the object
     * with this id instead (-1: nothing), with or without the player's vehicle, e.g. what a
     * player whose truck is destroyed looks at; it shows only living vehicles and guns.
     * ClearTargetInfoObject: the player's target again. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTargetInfoObject)(int32_t objectId);
    void(ENGINE_PROTOCOL_CALL* ClearTargetInfoObject)(void);

    /* The game takes the vehicle with this id as the player's (Lua GetPlayerVehicle(), so the
     * level scripts and cutscenes, the locations, the target info) while the player's keys still
     * drive, and the driving camera still follows, the player's own vehicle; -1: the own one
     * again. It ends by itself when the game gives the player another vehicle or a new level
     * starts. E.g. a teammate's truck carries the story while the player's is destroyed. Nonzero:
     * done (zero: not a vehicle, no player, or the patch failed; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetPlayerVehicleStandIn)(int32_t objectId);
    /* The stand-in's id; -1 for none. */
    int32_t(ENGINE_PROTOCOL_CALL* GetPlayerVehicleStandIn)(void);
    /* The player's own vehicle: the one behind a stand-in, else the player's; -1: none. */
    int32_t(ENGINE_PROTOCOL_CALL* GetOwnPlayerVehicleId)(void);

    /* The player's gameplay input from one device (EngineProtocolGameplayInput_*). 0 turns it
     * off: the key bindings do not get that device's presses (keyboard: every key down; mouse:
     * the buttons pressed and the wheel), so it does not drive the player's vehicle, fires,
     * zooms, sounds the horn or opens the game's panels; its releases still get through, so
     * nothing held stays on. The cursor, the mouse look and the game's windows (an edit box)
     * still get the device. Nonzero: on again. Nonzero result: done (zero: another device, or
     * not available in this game build). */
    int32_t(ENGINE_PROTOCOL_CALL* SetGameplayInputEnabled)(int32_t device, int32_t enabled);
    /* Nonzero: the device's gameplay input is on (the start). */
    int32_t(ENGINE_PROTOCOL_CALL* IsGameplayInputEnabled)(int32_t device);

    /* A town's gate (EngineProtocolTownGateState_*): Opening / Closing start its animation as the
     * town does it for the player's truck (Town::OpenGate / CloseGate: nothing when it already
     * opens or is open, closes or is closed); Open / Closed put it there at once (as a loaded
     * game does). Nonzero: done (zero: not a town, the town has no gate, or another state).
     * Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownGateState)(void* town, EngineProtocolTownGateState state);
    /* Whether a town lets the player in (opens its gate when the player honks at it), as Lua
     * town:SetOpenGateToPlayer does. Nonzero: done (zero: not a town). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownLetsPlayerIn)(void* town, int32_t letsIn);
    /* A town is ruined or not, as Lua town:SetRuined does (the game's interface is told). Nonzero:
     * done (zero: not a town). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownRuined)(void* town, int32_t ruined);

    /* The game turns a vehicle's physics off while it is farther than its "turn off" distance
     * (the game's DistToTurnOffPhysics) from the player's vehicle, and on again within the "turn
     * on" one; without physics the game moves the vehicle along simply and its velocity cannot be
     * set (e.g. another player's truck far from this player's). Nonzero anchor: the vehicle with
     * this id counts like the player's for that, so its own physics stays on and so does every
     * vehicle's near it; 0: stops. It ends by itself with the vehicle. Nonzero: done (zero:
     * not a vehicle, or not available in this game build; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehiclePhysicsAnchor)(int32_t objectId, int32_t anchor);

    /* Any vehicle takes the chests near it as the player's "take" does (Vehicle::TakeFromGround:
     * guns onto free gun slots, the rest into its trunk; what is left goes into a new chest).
     * groundCount (may be null): the items there were. Returns how many it took, -1: not a vehicle
     * or not available in this game build. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* TakeFromChests)(void* vehicle, int32_t* groundCount);
    /* Opens the inventory window as the player's "take" does when nothing was taken (the HUD
     * panel's command 2, its take left out). Nonzero: done (zero: no HUD panel seen yet - known
     * from the first PlayerTakeChestsEvent hook call - or not available). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* OpenInventoryWindow)(void);
    /* Whether the town would let this vehicle in now, by the checks the town makes when the
     * player honks (Town's GE_PLAYER_VEHICLE_HORN): the vehicle is alive and inside the town's
     * enter location (<town>_enter), the town lets the player in (SetTownLetsPlayerIn) and its
     * side is friendly to the vehicle's (the relationship of their belongs above 1); with or
     * without a gate (r1m1's TheGloohoe has none). Unlike the horn, any vehicle (the horn takes
     * only the player's, a player-controlled one), and whatever is on the town's entry / exit
     * path (the town itself takes one at a time: see LetVehicleIntoTown). Nonzero: it would; a
     * refusal is logged with the check that failed. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* CanTownLetVehicleIn)(void* town, void* vehicle);
    /* The town lets the vehicle in as it does the player's truck (Town::OpenGateToPlayer, without
     * TownEnteringEvent and with the gate's TownGateEvent): the gate opens, the vehicle is driven
     * along the entry path under the entry cinematic and the town's window opens at its end - for
     * the player's truck; no checks of CanTownLetVehicleIn but the free path. Nonzero: done (zero:
     * not a town or not a vehicle, or a vehicle is on the town's path). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* LetVehicleIntoTown)(void* town, void* vehicle);
    /* The wares a town's shop trades (the articles of its Workshop, in prototype id order), with
     * the prices its shop window shows now: up to capacity of them into articles (null with
     * capacity 0: only counted). Returns how many it has (above capacity: the rest left out), -1:
     * not a town or it has no shop. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetTownArticles)(void* town, EngineProtocolArticle* articles, int32_t capacity);
    /* Writes the ware article->prototypeId of a town's shop: its amount, its three price factors
     * and whether its stock regenerates (the rest is read only). Nonzero: done (zero: not a town,
     * no shop, or the shop does not trade it). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownArticle)(void* town, const EngineProtocolArticle* article);

    /* The extension's settings page: the game's Options get an "Extensions" tab listing every
     * extension that has one, and its page shows its settings in the look of the game's pages
     * (AddSetting). title: shown in the list and over the page. function (may be null) is called
     * with context whenever a value changes. Again: a new title and function. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetSettingsPage)(EngineProtocolExtension* self, const char* title,
                                                   EngineProtocolSettingChangedFunction function, void* context);
    /* Adds a setting to the end of the page (after SetSettingsPage); its value is the profile's,
     * or defaultValue. Nonzero: done (zero: no page, a bad or used id, a slider without a range, a
     * choice without choices; logged). */
    int32_t(ENGINE_PROTOCOL_CALL* AddSetting)(EngineProtocolExtension* self, const EngineProtocolSetting* setting);
    /* A setting's value now; defaultValue when unknown. */
    int32_t(ENGINE_PROTOCOL_CALL* GetSettingValue)(EngineProtocolExtension* self, const char* settingId,
                                                   int32_t defaultValue);
    /* Sets a setting's value (kept in range), shows it on the page and saves it; the change
     * function is called when it changed. Nonzero: done. */
    int32_t(ENGINE_PROTOCOL_CALL* SetSettingValue)(EngineProtocolExtension* self, const char* settingId,
                                                   int32_t value);

    /* The price of one of a ware (prototypeId) in a town's shop, as the shop would ask it with
     * stock of it in stock (-1: the stock it has): playerBuys nonzero - what the player pays,
     * zero - what the player gets for one (without an item's condition: what a ware fetches).
     * -1: not a town, no shop, or (buying) the shop does not trade it; selling one it has no
     * article of makes that article, as a sale does. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetTownWarePrice)(void* town, int32_t prototypeId, int32_t stock,
                                                    int32_t playerBuys);

    /* What a town's workshop asks for a service to any vehicle (e.g. another player's truck), by
     * its own prices (WorkshopServiceEvent): Repair - amount health of the part in slotName (null
     * or "CHASSIS": the vehicle's own health, at the chassis' unit price; another slot: that part's
     * health, as its repair prices it); Refuel - amount fuel; Recharge - amount shells of the gun
     * (EngineGun) in gun (slotName unused); Skin - a skin (amount unused). Priced as the workshop's
     * service lists price that many units, rounded as they round it. -1: not a town, no workshop, no
     * such part, not a gun, or an amount or price past what a list prices. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetWorkshopServicePrice)(void* town, void* vehicle, EngineProtocolWorkshopService service,
                                                           const char* slotName, void* gun, float amount);
    /* The health of a vehicle's part in slotName (its own, apart from the vehicle's: a cabin's, a
     * basket's, a gun's; "CHASSIS": the vehicle's health) and its maximum. Nonzero: done (zero: no
     * such part). SetVehiclePartHealth writes it (kept in 0 .. maximum) as a repair does. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetVehiclePartHealth)(void* vehicle, const char* slotName, float* health,
                                                        float* maximum);
    int32_t(ENGINE_PROTOCOL_CALL* SetVehiclePartHealth)(void* vehicle, const char* slotName, float health);
    /* Puts a skin (0 .. GetVehicleSkinCount() - 1, as the skin window counts them) on the vehicle as the skin window does,
     * and makes it the paid one of the skin window open for it now (or the next time it is
     * hidden, until the player buys a skin there): a skin bought there is taken back. Nonzero:
     * done. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetWorkshopSkin)(void* vehicle, int32_t skin);
    /* What the town asks (playerBuys nonzero) or gives for an item of that prototype in that
     * condition (0 .. 1: its health over its maximum), as for one in its exchange window
     * (WorkshopTradeEvent) or dragged in or out of its shop (ItemDraggedEvent), by the building
     * that trades it (the shop: wares, gadgets, guns; the other building: cabins, baskets,
     * trucks, chassis): a ware it has an article of at the article's price (sold: times the
     * condition), else the item's own price - the prototype's price times the town's coefficient
     * for it times the condition, sold for half. -1: not a town, no such building, no such
     * prototype. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetWorkshopItemPrice)(void* town, int32_t prototypeId, int32_t playerBuys,
                                                        float condition);
    /* The vehicle's part in slotName (an engine object: "CHASSIS" its chassis); null: no such
     * part. Game thread. */
    void*(ENGINE_PROTOCOL_CALL* GetVehiclePart)(void* vehicle, const char* slotName);
    /* An item's condition (a ware, a gun, a gadget, a vehicle part: an engine object): its health
     * over its maximum, 0 .. 1, what a town prices a sold one by (ItemDraggedEvent's condition); 1
     * when it cannot be read. Game thread. */
    float(ENGINE_PROTOCOL_CALL* GetItemCondition)(void* item);
    /* The part of the day the world shows (the weather manager's DayTime, data\Weather.xml's
     * parts): 0 .. 3, 3 night; -1 without a level. The engine picks it from the game time only when
     * it applies the weather (WeatherAppliedEvent), so it can lag behind the clock. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetDayTime)(void);
    /* Keeps the part of the day at dayTime (0 .. 3) on every later weather apply, whatever the game
     * time says (-1: picked from the game time again), and applies the weather now. Nonzero: done
     * (zero: a bad part, or the weather apply could not be patched; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetDayTime)(int32_t dayTime);
    /* What belong1's side thinks of belong2's (the relationship manager, data\gamedata\
     * relationship.xml and what scripts changed since): 1 enemy, 2 neutral, 3 ally, 4 the same
     * belong; 0 without a relationship manager (no level). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetRelationship)(int32_t belong1, int32_t belong2);
    /* The pool of shells a full gun of its kind has (its prototype's): what a workshop's recharge
     * fills the gun's pool to. -1 for a null gun. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetGunFullShellsInPool)(void* gun);
    /* Nonzero watch: the object with this id (any object with a physics body) raises
     * PhysicsObjectMovedEvent whenever it moves; 0: stops. It ends by itself with the object
     * (and with the level). Nonzero: done (zero: no such object, not a physics object, or the
     * physics could not be patched; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* WatchPhysicsObject)(int32_t objectId, int32_t watch);
    /* The vehicle with this id loses a part as VehiclePartLostEvent tells (raising that event; a
     * listener blocking it blocks this one too, which still counts as done): the part in slotName, or the wheel at
     * wheelIndex when slotName is null or "". The HUD's contour of the vehicle (the outline of the
     * cursor's target) is hidden first, as Vehicle::Die does, so no piece keeps it. Nonzero: done
     * (zero: not a vehicle, no such part or wheel, the CHASSIS of a living vehicle - in the game only
     * its death takes that off, and the engine's vehicle update reads it unchecked -, or the engine
     * could not be patched; logged).
     * Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* LoseVehiclePart)(int32_t vehicleObjectId, const char* slotName, int32_t wheelIndex,
                                                   EngineProtocolVehiclePartLoss loss, float force);
    /* Puts the physics object with this id at position (x, y, z: its world position, as Lua
     * obj:GetPosition gives it) as the physics objects' own SetPosition does, but without what a
     * class adds to it: Lua obj:SetPosition puts a resting chest on the ground's height (half of
     * it in the ground). Nonzero: done (zero: no such physics object, or it has no body; logged).
     * Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetPhysicsObjectPosition)(int32_t objectId, const float* position);
    /* Nonzero: the object with this id is one the interface made for a window, not for the world
     * (ObjectCreatedEvent's interfaceObject: a workshop's "VehicleToSell", an object view's
     * "TempObj"); the window deletes it again. Objects are known from when object creation is
     * patched (the first listener of a creation event, or the first call of this). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* IsInterfaceObject)(int32_t objectId);
    /* Every quest's state (by quest id) into states, up to capacity of them (null with 0: only
     * counted); returns how many quests there are (above capacity: the rest left out), -1 without
     * a level. The names are the engine's text. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetQuestStates)(EngineProtocolQuestState* states, int32_t capacity);
    /* Writes the quest state->questName's state (questId is not read): can be given, taken,
     * complete status, take time. notify nonzero: the game shows the change as its own (a quest
     * taken, complete or failed gets its line in the quest log and on the screen); zero: written
     * silently (e.g. every quest at once). Never runs the quest's scripts and raises no event.
     * Nonzero: done (zero: no level, no such quest, or the quest scripts could not be patched;
     * logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetQuestState)(const EngineProtocolQuestState* state, int32_t notify);
    /* The player's quest items (their prototype names, in their order; a name may come twice)
     * into prototypeNames, up to capacity of them (null with 0: only counted); returns how many
     * there are, -1 without a player. The names are the engine's text: copy them before the list
     * changes. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetQuestItems)(const char** prototypeNames, int32_t capacity);
    /* Adds (add nonzero) or removes (the first of that name) a quest item as Lua g_Player:
     * AddQuestItem / RemoveQuestItem do (the quest items' window follows), without
     * QuestItemChangeEvent. Nonzero: done (zero: no player, an unknown or not quest item
     * prototype, nothing of that name to remove; logged by the game). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* ChangeQuestItem)(const char* prototypeName, int32_t add);
    /* The variables of the trigger with this object id (Lua trigger:SetVar / Var) into variables,
     * up to capacity of them (null with 0: only counted), in their names' order; returns how many
     * it has, -1 for no trigger. Names and texts are the engine's: copy them before the trigger
     * changes. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetTriggerVariables)(int32_t triggerObjectId, EngineProtocolTriggerVariable* variables,
                                                       int32_t capacity);
    /* Reloads the gun as the player's reload key does (Gun::Reload: it starts recharging unless
     * its charge is full, it recharges already or its pool is empty), without GunReloadEvent.
     * Nonzero: the gun is recharging now, or its charge is full (zero: neither, a null gun, or the
     * engine could not be patched; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* ReloadGun)(void* gun);
    /* The town's storage of that kind (a Repository, as ObjectRepositoryChangedEvent names it;
     * its items: layouts repositoryItemsBegin, EngineRepository): the first of the town's
     * workshops that has one; null when none has (or no town). Game thread. */
    void*(ENGINE_PROTOCOL_CALL* GetTownStorage)(void* town, EngineProtocolStorageKind kind);
    /* Puts the object with this id (one in no repository: e.g. just made by Lua CreateNewObject)
     * into the town's storage of that kind (-1: the one the workshop sorts it into, by its
     * prototype's resource type) at its place (placeX / placeY -1: the first free place, also when
     * that place is taken), as the level's file does it. Nonzero: done (zero: no such storage or
     * object, no room; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* PutIntoTownStorage)(void* town, int32_t objectId, EngineProtocolStorageKind kind,
                                                      int32_t placeX, int32_t placeY);
    /* Takes the object with this id out of the repository it lies in (a storage, a trunk) and
     * removes it from the game, as a workshop drops its objects. Nonzero: done (zero: no such
     * object, or it lies in no repository). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* RemoveRepositoryObject)(int32_t objectId);
    /* Zero: from now on the towns' storages are filled only through this API - a level's file
     * loads them empty (no trucks, cabins, baskets of its own) and the towns make no guns for them
     * (a co-op client, whose storages are the host's). Nonzero (as the game starts): the game fills
     * them. Returns nonzero when it took effect (zero: the engine could not be patched; logged).
     * Game thread, before the level loads. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownStoragesFilledByGame)(int32_t filled);
    /* The ids of the affixes applied to the object with this id (an item's random prefixes and
     * suffixes, e.g. a shop's gun's) into affixIds, up to capacity of them; returns how many it
     * has, -1 for no such object. The ids are the same in every game (the game's data). Game
     * thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetObjectAffixes)(int32_t objectId, int32_t* affixIds, int32_t capacity);
    /* Applies the affix with this id to the object with this id, as Lua obj:ApplyAffixByName
     * does. Nonzero: done (zero: no such object or affix, or the object's prototype takes no
     * affixes of it). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* ApplyObjectAffix)(int32_t objectId, int32_t affixId);
    /* Sets the condition of an item that is a vehicle part (a gun, a cabin, a basket): its health
     * as that share (0 .. 1) of its maximum, as a repair writes it (GetItemCondition reads it).
     * Nonzero: done (zero: not a vehicle part). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetItemCondition)(void* item, float condition);
    /* The free place nearest to center (x, y, z) for a physics object of this radius (metres, above
     * 0), by the game's search for the place of the box a full trunk drops by its truck, with the
     * world's static geometry (buildings, rocks) counting as well as the physics objects: center
     * itself when nothing is there, else the first free one on rings of radius, 2 radius, ... up
     * to 100 m in eight world directions (+x, -x, +z, -z, then the diagonals); the height stays
     * center's. Written to place (x, y, z). Nonzero: found (zero: nothing free within 100 m, or
     * no level; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* FindFreePlace)(const float* center, float radius, float* place);
    /* Nonzero: the object's name begins as the engine names a player's truck ("PlayerVehicle_"):
     * a player's truck, or the engine's copy of one (the workshop's try-on trucks, which hang on
     * no player). Zero: another name, or no such object. Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* HasPlayerVehicleName)(int32_t objectId);
    /* The breakable groups of the vehicle's part in slotName ("CHASSIS": its chassis), in their
     * order, up to capacity of them into groups (may be null with 0); returns how many it has, -1
     * without that part or its model. SetVehiclePartGroups writes them (count: as many as it has):
     * each health kept in 0 .. its maximum, each state in 0 .. its stateCount - 1 (maximum and
     * stateCount are not written); a changed state goes onto the model as a hit puts it there
     * (without the hit's effects: flying pieces, the broken group's fire, the sound). The part's
     * own health is GetVehiclePartHealth's. Nonzero: written (zero: no such part or model, or
     * another count). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetVehiclePartGroups)(void* vehicle, const char* slotName, EngineProtocolPartGroup* groups,
                                                         int32_t capacity);
    int32_t(ENGINE_PROTOCOL_CALL* SetVehiclePartGroups)(void* vehicle, const char* slotName,
                                                         const EngineProtocolPartGroup* groups, int32_t count);
    /* The sides' range (relationship.xml's MinPlayerID .. MaxPlayerID) into minimum / maximum.
     * Nonzero: done (zero without a relationship manager: no level). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetSideRange)(int32_t* minimum, int32_t* maximum);
    /* The tolerance of the pair belong1, belong2 (0 .. 3; 4 for the same side) into tolerance.
     * Nonzero: done (zero: no relationship manager, a side outside the range). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetTolerance)(int32_t belong1, int32_t belong2, float* tolerance);
    /* Sets the pair's tolerance as Lua SetTolerance does, without ToleranceChangeEvent. Nonzero:
     * done (zero: no relationship manager, the same side, a side outside the range). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetTolerance)(int32_t belong1, int32_t belong2, float tolerance);
    /* Nonzero angers: the hits of the vehicle with this object id change the tolerances like the
     * player's vehicle's do (the hit object's side toward the player's vehicle's side, by the share
     * of its health lost); 0: stops. It ends by itself with the vehicle. Nonzero: done (zero:
     * not a vehicle, or not available in this game build; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleAngersSides)(int32_t objectId, int32_t angers);
    /* Starts the talk with the npc of this object id as a click on its button does, in the talk
     * window of the last NpcTalkStartEvent or NpcTalkEndEvent, without NpcTalkStartEvent. Nonzero:
     * it started (zero: no talk window known yet, it is not shown, no such npc; logged). Game
     * thread. */
    int32_t(ENGINE_PROTOCOL_CALL* TalkWithNpc)(int32_t npcObjectId);
    /* Runs the Lua script as a conversation runs a reply's result: with GetCurNpc() the npc of
     * this object id (-1: none), as the chunk "ConversationWnd", without DialogReplyEvent.
     * Nonzero: it ran without an error (zero: an error, in the game's log; no such npc). Game
     * thread. */
    int32_t(ENGINE_PROTOCOL_CALL* RunNpcScript)(int32_t npcObjectId, const char* script);
    /* Picks the reply of this name (a "PLAYER" reply of the dialogs' files) in the open
     * conversation as the player's click does: its result runs (DialogReplyEvent), the npc
     * answers; without DialogPickEvent. The reply need not be one the list offers. Nonzero: picked
     * (zero: no conversation is open, no such reply or it is the npc's; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* PickDialogReply)(const char* replyName);
    /* The workshop exchange window's deal for a cabin or basket, on any vehicle and in any town:
     * part (a Cabin or Basket lying in the town's storage, on no vehicle) goes onto vehicle by the
     * game's own exchange, with a try-on truck made as the window makes one: the guns (and a
     * cabin's gadgets) on the vehicle's old part go to the town with it, the ones on the new part
     * come along, the vehicle keeps its skin, and for a basket the trunk items whose object ids
     * soldIds lists (soldCount of them) go to the town, the rest stays in the new trunk. The town's
     * storage and shop change as the game's deal changes them (ObjectRepositoryChangedEvent); no
     * money changes. Nonzero: done (zero: no town, vehicle or such part, the engine refused it, or
     * not available in this game build; logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* ExchangeVehiclePart)(void* town, void* vehicle, int32_t partObjectId,
                                                       const int32_t* soldIds, int32_t soldCount);
    /* The towns' jobs (dynamic quests) of the object table, up to capacity of them into quests (may
     * be null with 0); returns how many there are. GetDynamicQuest reads the one with this object
     * id: nonzero when it is one. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetDynamicQuests)(EngineProtocolDynamicQuest* quests, int32_t capacity);
    int32_t(ENGINE_PROTOCOL_CALL* GetDynamicQuest)(int32_t questId, EngineProtocolDynamicQuest* quest);
    /* Makes a town's job as the game does (DynamicQuestCreateEvent): of this type (a
     * DynamicQuestCreateEvent's, or GetDynamicQuests'), about targetId, given by the town hirerId;
     * reward: its money (below 0: the game's own). Returns its object id, -1 when none was made
     * (blocked, or the game could not: logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* CreateDynamicQuest)(int32_t type, int32_t targetId, int32_t hirerId, int32_t reward);
    /* Changes a job's status as the game does (DynamicQuestStatusEvent; the game takes only a job
     * that is not taken or taken). Nonzero: its status is it now (zero: no such job, blocked, or
     * refused by the game). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetDynamicQuestStatus)(int32_t questId, EngineProtocolDynamicQuestStatus status);
    /* The vehicles (object ids) that count as the player's for this job, instead of the player's
     * own vehicle: their arrival at a reach job's target, their kills for a hunt, their distance to
     * a convoy's escorted vehicle (the nearest). count 0: the player's vehicle again. A job that
     * leaves the game forgets them. Nonzero: kept (zero: no such job, or not available in this
     * game build: logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetDynamicQuestVehicles)(int32_t questId, const int32_t* vehicleIds, int32_t count);
    /* The workshop exchange window's deal for the whole truck, by the game's own steps, on a
     * vehicle any object holds (a team; the game's own deal: the Player): the town's truck for
     * sale truckObjectId (in its workshop's storage of trucks) takes vehicle's place in its holder
     * (the old one's position, rotation, side and god mode, on the ground, physics on); before it,
     * the trunk items of vehicle whose object ids soldIds lists (soldCount of them) go to the town;
     * last, vehicle goes to the town (into its storage of trucks, with what it carries and the rest
     * of its trunk). The town's storages change as the game's deal changes them
     * (ObjectRepositoryChangedEvent); no money changes. Nonzero: done (zero: no town, vehicle,
     * holder or such truck for sale, or not available in this game build; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ExchangeVehicle)(void* town, void* vehicle, int32_t truckObjectId,
                                                   const int32_t* soldIds, int32_t soldCount);
    /* The quest questName gets its lines in the quest log as a saved game's load gives them, from
     * its state as it is now (the game's own function: "taken" when taken, then "complete" or
     * "failed"); for a state SetQuestState wrote silently. The quest log fills only from these
     * lines, so a state written silently is not in it until then. No script runs, no event.
     * Nonzero: done (zero: no level or no such quest; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowQuestInLog)(const char* questName);
    /* A gun or gadget of the town's shop dragged onto vehicle's empty slotName, as the item windows
     * do it on any truck: partObjectId (lying in one of the town's storages) leaves the storage and
     * goes onto the slot, the very object (its affixes and condition). Not a cabin's or basket's
     * slot (ExchangeVehiclePart). The storage changes as the game's drag changes it
     * (ObjectRepositoryChangedEvent); no money changes. Nonzero: done (zero: no town, vehicle, such
     * part in the town's storages, the slot holds a part or did not take it - then the part is back
     * in the storage - or not available in this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* BuyVehicleSlotPart)(void* town, void* vehicle, const char* slotName,
                                                      int32_t partObjectId);
    /* The gun or gadget on vehicle's slotName dragged into the town's shop, as the item windows do
     * it: it comes off the slot and goes into the town's storage of its kind (the first free place),
     * then the shop repairs it and loads a gun full, as it keeps what it buys. No money changes.
     * The part's object id; -1 when there is none, the storage did not take it (then it is back on
     * the slot) or it is not available in this game build (logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SellVehicleSlotPart)(void* town, void* vehicle, const char* slotName);
    /* Repeats a hit (a VehiclePartHealthChangedEvent's) on the vehicle's part in slotName
     * ("CHASSIS": its chassis) with the game's own VehiclePart::DamageGroup, as the hit itself ran
     * it: the bullet hole, the group's health lowered by hit->amount and, when its visual state
     * changes, the change on the model with its sparks, sound and flying pieces; a group broken to
     * no health gets its fire or smoke (also with amount 0, when its health is already gone, as a
     * saved game's broken group has it). The part's own health and the vehicle's are not touched.
     * Raises VehiclePartHealthChangedEvent (Hit, damage source -1). Nonzero: done (zero: no such
     * part or its model). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ReplayVehiclePartHit)(void* vehicle, const char* slotName, const EngineProtocolPartHit* hit);
    /* The inventory window's ground of vehicle (any truck: the window's own is the player's), as
     * its Show fills it: each of the count chests in chestIds gives its items to the vehicle's
     * ground repository (EngineVehicle::GetGroundRepository); the caller checks that they are
     * near. How many chests did; -1 for no vehicle or ground, or not available in this game build
     * (logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* OpenVehicleGround)(void* vehicle, const int32_t* chestIds, int32_t count);
    /* ... closed as the window's Hide does: the chests get back what is left of their items (a
     * chest left empty is removed) and the rest of the ground goes into a new chest by the vehicle
     * (RepositoryOverflowEvent first). While the inventory window shows the vehicle, its ground view then shows
     * the empty ground, so items removed afterwards are in none of its cells. Nonzero: done (logged when not). Game
     * thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* CloseVehicleGround)(void* vehicle);
    /* Up to amount of that prototype from one repository into another (a truck's cargo and
     * ground), as the window's repository windows give and take a dragged item: an object goes
     * itself (its affixes and condition), wares as a stack. How many moved (fewer: not that many,
     * or no room - the rest stays); -1 for no repositories (logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* MoveRepositoryItems)(void* from, void* to, int32_t prototypeId, int32_t amount);
    /* A gun slot's window gives vehicle's part on slotName to a repository's (taken off, then put
     * at the repository's first free place). Not a cabin's or basket's slot. The part's object id;
     * -1 when the slot holds no gun or gadget or the repository has no room (then it stays on the
     * slot; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* TakeVehicleSlotPart)(void* vehicle, const char* slotName, void* repository);
    /* ... and the other way: partObjectId, a gun or gadget lying in repository, onto vehicle's
     * empty slotName. Nonzero: done (zero: not such a part or slot, the slot holds a part or did not
     * take it - then the part is back in the repository; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* PutVehicleSlotPart)(void* vehicle, const char* slotName, void* repository,
                                                      int32_t partObjectId);
    /* PickDialogReply for a town job line (DynamicDialogsGlobal.xml, e.g. Dynamic00_Hunt00): the
     * open talk's window first takes questObjectId, a town job of the npc's town, as the job the
     * line is about (as a click on it does), then the line is picked. Nonzero: picked (zero: no
     * such job, reply or open talk; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* PickDialogJobReply)(const char* replyName, int32_t questObjectId);
    /* An item the player sells to the town's shop, as the shop's windows take one dragged out of a
     * truck's trunk: objectId leaves the repository it lies in, and the town takes it as the game's
     * sale to a town does - a ware goes into the shop's stock (the object is deleted), anything
     * else into the town's storage of its kind, then repaired and a gun loaded full (the shop's
     * keeping of what it buys). No money changes. Nonzero: done (zero: it lies in no repository,
     * no town, or the town has no room - then it is back where it was; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SellTownItem)(void* town, int32_t objectId);
    /* Wares the player buys from the town shop's list: the shop's stock of prototypeId goes down
     * by count (the game's own sale, which also counts the player's bought wares; the wares
     * themselves are the caller's to make, as the shop window makes them into the truck's trunk).
     * Nonzero: done (zero: the stock is lower, or the town has no shop of it). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SellTownWares)(void* town, int32_t prototypeId, int32_t count);
    /* objectId out of the repository it lies in and into another (its first free place), as the
     * item windows move one (e.g. a town storage's item bought into a truck's trunk). Nonzero: done
     * (zero: it lies in no repository, or there is no room - then it stays; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* MoveRepositoryObject)(int32_t objectId, void* to);
    /* The vehicle's fuel (its chassis'), kept in 0 .. its maximum, written as the workshop's refuel
     * writes it: through the chassis' fuel property (its check and listener are told). Nonzero:
     * written (zero: no vehicle or no chassis). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleFuel)(void* vehicle, float fuel);
    /* What the town asks (playerBuys nonzero) or gives for the item object objectId, as the town's
     * trade window prices it: its shop's price of that object (a ware at its article's price, sold
     * times its condition; anything else its own price, its affixes and condition too, sold for
     * half). Below 0: -1 no such town or object, -3 no shop of the town takes it. Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetTownObjectPrice)(void* town, int32_t objectId, int32_t playerBuys);

    /* Texts: the game keeps one table of id -> text for everything it shows (its string files
     * data\if\strings\*.xml, one language per install); its scripts show a text by its id, and a
     * window's layout file shows a caption or tip "^id^" as that id's text. The calling
     * extension's own texts go into the same table, from its folder data\extensions\<name>\text:
     * en.xml (every id), then <language>.xml, whose ids replace en.xml's (one it lacks stays
     * English). The files are written like the game's string files (<resource><string id="..."
     * value="..."/></resource>, windows-1251, so Latin and Cyrillic). language: "en", "ru", ...;
     * null or "": the game's own (GetGameLanguage). The files are read by the game's own loader
     * once the game has its texts: at once, or before the first text use (GetText, a window made
     * from a layout file). Give the ids the prefix "ep_" plus the extension's short name (e.g.
     * "ep_mp_"): an id the game has would replace its text. Nonzero: the folder has en.xml. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* AddExtensionTexts)(EngineProtocolExtension* self, const char* language);
    /* The text of id, the game's or an extension's (ids are compared without case); null when there
     * is none. The engine's text: copy it. Game thread. (since API 1.3) */
    const char*(ENGINE_PROTOCOL_CALL* GetText)(const char* id);
    /* The language of the game's own texts: "ru" (Russian) or "en". Game thread. (since API 1.3) */
    const char*(ENGINE_PROTOCOL_CALL* GetGameLanguage)(void);
    /* ExchangeVehiclePart after the exchange window's drags between the two trucks: each of the
     * moveCount moves takes the gun or gadget on vehicle's fromSlot onto toSlot of the new part (on
     * the window's try-on truck, as the drag does; the new part's own one there goes to the town
     * first), so it comes along with the new part and does not go to the town with the old one.
     * Nonzero: done (zero: as ExchangeVehiclePart, or a move could not be made - then the moved
     * ones are back on vehicle and nothing was traded; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ExchangeVehiclePartMoving)(void* town, void* vehicle, int32_t partObjectId,
                                                             const int32_t* soldIds, int32_t soldCount,
                                                             const EngineProtocolSlotMove* moves, int32_t moveCount);
    /* The gun or gadget on from's fromSlot dragged onto to's empty toSlot, as a gun slot's window
     * takes one from another truck's (the exchange window's two trucks; a truck for sale lying in
     * a town's storage too): the very object, its affixes and condition. Not a cabin's or basket's
     * slot. Nonzero: done (zero: no such part, the slot holds one or did not take it - then it is
     * back on its slot - or not available in this game build; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* MoveVehicleSlotPart)(void* from, const char* fromSlot, void* to, const char* toSlot);
    /* The playing cinematic skipped as the player's skip key does, without CinematicEvent's
     * SkipAsked (its Skipped follows once it ended); a town's entry / exit drive only when
     * townCinematicToo is nonzero. Nonzero: asked (zero: no cinematic plays, a town's was left, or
     * this game build has no skip handler). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SkipCinematic)(int32_t townCinematicToo);
    /* The vehicle hidden as the game's Lua SetInvisible does (not drawn, no collisions, silent,
     * the vehicle it tows too; its parts with it), or shown again (SetVisible). While hidden its
     * physics stays off (it would fall without collisions) and it takes no damage (god mode; the
     * one it had is back when shown). The AI neither sees it nor takes it as a target, and stops firing
     * at it (since API 1.34). Nonzero: done or already so (zero: no such vehicle, or not available in
     * this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleHidden)(int32_t objectId, int32_t hidden);
    /* The object id of the vehicle the open inventory window shows (the player's truck); -1 while
     * the window is closed. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetInventoryWindowVehicleId)(void);
    /* Nonzero while the player drags an item between item windows (the inventory window's trunk,
     * gun slots and ground, a town's windows). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsDraggingItem)(void);
    /* The open inventory window filled again as its opening fills it: the chests near its vehicle
     * give their items to the vehicle's ground (CloseVehicleGround it first: filling clears the
     * ground, and what lay there would belong to no chest), and the ground's part of the window
     * shows them. Nonzero: done (zero: the window is closed, its ground is not empty, an item is
     * being dragged, removed objects wait for their deletion (IsRemovingObjects), or not
     * available in this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* FillInventoryWindow)(void);
    /* The exchange window's try-on truck for a cabin or basket, made for any truck as the window
     * makes one when the part is dropped on the player's truck: a truck of vehicle's prototype,
     * cleared, with the part (a Cabin or Basket lying in a town's storage, on no truck) on it. Its
     * guns and gadgets are the part's own; vehicle is not changed. The try-on truck's object id;
     * -1 when part is no such part or not available in this game build (logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* MakeTradeVehicle)(void* vehicle, int32_t partObjectId);
    /* A try-on truck of MakeTradeVehicle given up, as the window's cancel does: its cabin or basket
     * comes off (it stays in its storage), then the truck is deleted with whatever else it carries.
     * Nonzero: done (zero: no such try-on truck; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* DeleteTradeVehicle)(int32_t tradeVehicleObjectId);
    /* The exchange window's deal for a cabin or basket with a try-on truck of MakeTradeVehicle,
     * as ExchangeVehiclePart: what the try-on truck carries on its part then (the part's own guns
     * and gadgets, and those moved onto it from vehicle) comes along with the part onto vehicle,
     * what vehicle's old part carries goes to the town with it, and (a basket) the trunk items
     * whose object ids soldIds lists go to the town. The try-on truck is deleted. No money changes.
     * Nonzero: done (zero: not done, the try-on truck stays; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ExchangeVehiclePartWith)(void* town, void* vehicle, int32_t tradeVehicleObjectId,
                                                           const int32_t* soldIds, int32_t soldCount);
    /* Nonzero while objects removed this frame (Lua obj:Remove, the game's own removals) wait for
     * the frame's deletion pass: until then they still lie in their chests and repositories, so
     * FillInventoryWindow refuses (the ground would list them past their deletion). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsRemovingObjects)(void);
    /* Nonzero: a vehicle other than the player's own truck and the truck the game takes as the
     * player's (a stand-in), with the name of one of them: the engine's copy of it (the workshop's
     * try-on trucks keep the copied truck's name, which is a level's own name such as "MyCar" as
     * well as the engine's "PlayerVehicle_..."; they hang on no player, lie in no repository and
     * are no interface objects). Zero: another vehicle, or no such object. Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsPlayerVehicleCopy)(int32_t objectId);
    /* Blocks the player's actions (EngineProtocolPlayerAction_* bits; 0: none): their keys and mouse
     * buttons do not turn their impulses on, so the player's truck is not driven, its guns do
     * not fire or reload, the inventory window does not open by its key and nothing is taken from
     * chests. A key or button held when the block starts is released at once (a release still
     * gets through). The other keys (the menus, the map, the camera, a cutscene's skip) are not
     * changed. Nonzero: done (zero: not available in this game build; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetPlayerActionsBlocked)(int32_t actions);
    /* The player's actions blocked now (EngineProtocolPlayerAction_* bits). (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetPlayerActionsBlocked)(void);
    /* Nonzero while the talk window (TalkWithNpcDlg, the window of the last NpcTalkStartEvent or
     * NpcTalkEndEvent) is shown; zero when it is hidden or not known yet. Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsNpcTalkWindowShown)(void);
    /* The talk window (TalkWithNpcDlg) of the last NpcTalkStartEvent or NpcTalkEndEvent; null when
     * none is known yet. Shown, it is a child of the root window (GetUiWindowId of it, then
     * IsUiWindowShown; MoveUiChildWindowToFront on its parent puts it over the others). Game
     * thread. (since API 1.3) */
    void*(ENGINE_PROTOCOL_CALL* GetNpcTalkWindow)(void);
    /* A part of the open conversation (EngineProtocolDialogWindow): an engine window (an
     * EngineWindow of the SDK); null when no conversation is open (none has said a line since the
     * last talk's end). Game thread. (since API 1.3) */
    void*(ENGINE_PROTOCOL_CALL* GetDialogWindow)(int32_t part);
    /* A line of the open conversation's replies' list in the game's hover colour (highlighted
     * nonzero) or its own colour again, as the mouse entering or leaving it colours it, without
     * DialogReplyHoverEvent and without the line's hovered state (the mouse's own). The line: the
     * one of the reply replyName, else (null, "" or no such line) the one at index (from 0).
     * Nonzero: done (zero: no conversation is open or no such line). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* HighlightDialogReply)(const char* replyName, int32_t index, int32_t highlighted);
    /* The text colour (ARGB) of a reply line under the mouse (hovered nonzero) or of the lines
     * otherwise, as the game colours them (e.g. for a text "@AARRGGBB..." in the same colour).
     * Game thread. (since API 1.3) */
    uint32_t(ENGINE_PROTOCOL_CALL* GetDialogReplyColor)(int32_t hovered);
    /* The player leaves the town's window as its leave does (quick: no exit cinematic), without
     * TownLeaveAskedEvent: what a blocked one asked - its panel, when it is shown again (ShowTownWindow),
     * closed as Lua MotherPanel:LeaveTown closes it (the town tabs come off it); else the UI's leave
     * alone. Nonzero: done (zero: no town window, not available in this game build; logged). Game
     * thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* LeaveTownFromWindow)(int32_t quick);
    /* The vehicle driven along the town's entry path (entering nonzero) or exit path as the town's
     * own entry and exit drive it - put at the path's start, then along the path - without the
     * cinematic and without touching the gate. Nonzero: driving
     * (zero: no such path, not a town or vehicle, not available; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* DriveVehicleOnTownPath)(void* town, void* vehicle, int32_t entering);
    /* The vehicle a ghost to the other vehicles (nonzero) or not: it and every other vehicle pass
     * through each other - no contact, no collision damage - while it still stands on the ground
     * and touches the rest of the world. Zero: solid at once (inside another vehicle the physics
     * throws the two apart: RemoveVehicleGhostWhenPossible). Nonzero: done (zero: no such
     * vehicle, not available; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleGhost)(int32_t objectId, int32_t ghost);
    /* The ghost (SetVehicleGhost) solid again once it touches no other vehicle: at once when it
     * touched none in the last physics collision pass, else after the first pass in which it
     * touches none (VehicleGhostRemovedEvent), so one inside another is not thrown out of it.
     * Nonzero: it is still a ghost, waiting (zero: solid, at once or already). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RemoveVehicleGhostWhenPossible)(int32_t objectId);
    /* The town's window opened as the game opens it at an entry's end (its town panel with the
     * town's name, its buildings' tabs, the first one open), e.g. after a TownLeaveAskedEvent that
     * was blocked: the leave button hides the panel all the same. Posted: shown in the next frames.
     * Nonzero: posted (zero: not a town, not available; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowTownWindow)(void* town);
    /* The vehicle placed at the end of the town's entry path (entering nonzero) or exit path, on
     * the ground, turned along the path's last stretch, standing - as the town places one at the
     * path's start (where the town's drive along it ends; a drive on it stops there). Nonzero:
     * placed (zero: no such path, not a town or vehicle; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* PlaceVehicleAtTownPathEnd)(void* town, void* vehicle, int32_t entering);
    /* Burns the fuel of seconds of driving as the game burns its player's truck's each update (it
     * burns no other vehicle's): its mass * |drive-direction| * its cabin's fuel consumption *
     * seconds * the game's scale. Nonzero: burnt (zero: no cabin or chassis). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* BurnVehicleFuel)(void* vehicle, float seconds);
    /* What the game shows as the object's name (the target info's: its FullName, else its
     * prototype's name in the game's language), into buffer with its terminating zero, cut to size - 1
     * bytes. Its whole length (0: none; size or more: cut). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetObjectShownName)(int32_t objectId, char* buffer, int32_t size);
    /* Nonzero rams: the vehicle with this object id rams like the player's vehicle - the damage
     * its ram does to a vehicle that is not the player's is multiplied as the game multiplies the
     * player's (the console variable ai_enemies_ramming_damage_coeff, data\config.cfg); 0: no
     * longer. It ends by itself with the vehicle. Nonzero: done (zero: not a vehicle, or not
     * available in this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleRamsAsPlayer)(int32_t objectId, int32_t rams);
    /* Plays the interface sound of this name, as the game's own windows play theirs (a button's
     * click, the "take" by chests): the sounds of data\if\frames\uischema2.xml (<SoundInfo Name
     * File Looped>, e.g. "SOUND_PICKUP_ITEMS_FROM_GROUND"), looped as their Looped says. Nonzero:
     * it plays (zero: no sound system, the sounds are off, or no such sound). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* PlayInterfaceSound)(const char* soundName);
    /* The window the keys go to first, as the game's own key dispatch chooses it: the window with
     * the keyboard focus (e.g. an edit box being typed into), or the top modal window when the focus
     * is not inside it; null while they go to the game (no window has the focus, no modal window is
     * open). The key bindings (KeyboardInputEvent) get every key besides. Game thread.
     * (since API 1.3) */
    void*(ENGINE_PROTOCOL_CALL* GetKeyboardWindow)(void);
    /* A hunt job's seconds since it was taken (its update adds the frame time while it is taken and
     * finishes it at its prototype's limit). Nonzero: written to seconds (zero: no such job, or not
     * a hunt). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetDynamicQuestHuntTime)(int32_t questId, float* seconds);
    /* Sets them (0 or more): the hunt finishes when they reach the limit. Nonzero: set (zero: no
     * such job, or not a hunt). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetDynamicQuestHuntTime)(int32_t questId, float seconds);
    /* Headless (a game nobody watches or plays: a dedicated server): its window hidden and never
     * active (no taskbar button), its frames drawn but not shown, its input not read, the game
     * running as with an active window. Nonzero headless off again: the window shown and activated,
     * the frames shown, the input read. Nonzero: done. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetHeadless)(int32_t headless);
    /* Loads the current profile's saved game of that folder name (data\profiles\<profile>\saves\
     * <saveName>, e.g. "00000003") as the game's load window does (LoadGameRequest is not raised);
     * also from the main menu.
     * Nonzero: loaded. Game thread, at the start of a frame (FrameEvent). (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* LoadSavedGame)(const char* saveName);
    /* ComboBoxWnd: selects the first item whose item data is data, as a player's choice; returns
     * its index, -1 when none has it. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SelectUiComboBoxData)(void* comboBox, int32_t data);
    /* Ends the game as the main menu's Quit does once answered yes (asks nothing): the quit is
     * posted, the game ends within its next frames. Nonzero: posted. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* QuitGame)(void);
    /* Saves the game as the save window does (SaveGameRequest is not raised): into the current
     * profile's saves\<saveName>, with description in the save list; quick: as the quick save.
     * Nonzero: saved. Game thread, at the start of a frame. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SaveGame)(const char* description, const char* saveName, int32_t quick);
    /* Opens the game's load window as the menus' Load Game does (at the next frame's messages).
     * Nonzero: asked. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowLoadWindow)(void);
    /* Holds the level (held nonzero) with the game's own pause, kept on at the start of every
     * frame whatever SetPauseAllowed says: frame time 0 - no object, physics, trigger timer or game
     * time moves; its update and LevelTick go on. 0 lets it run again. Nonzero: done. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetLevelHeld)(int32_t held);
    /* ComboBoxWnd: the item data of its selected item, -1 when none is selected. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiComboBoxSelectedData)(void* comboBox);
    /* Nonzero when point (x, y, z) lies in the model's box of the DummyObject with this id (a
     * script's building), grown by margin on every side, the box turned and placed as the object is
     * (a truck's place under a building just placed: ScriptObjectPlacedEvent). Zero for any other
     * object or one without a model. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsInObjectModelBox)(int32_t objectId, const float* point, float margin);
    /* The camera of the frame being drawn as the game's shaders get it (mViewProj): the renderer's
     * view times its projection, 16 floats, row-major, for row vectors - clip = (x, y, z, 1) *
     * matrix; on screen, clip x / w and y / w in -1 .. 1 (y up), in front of the camera while w > 0.
     * Read in RenderPresentEvent it is the camera of the frame shown. Nonzero: written (zero: no
     * renderer, or no [renderer] in the engine data). (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetViewProjection)(float* matrix);
    /* Reads the current profile's saves again into the list the load window shows: the game reads
     * it when the profile loads and adds only its own saves, so a save another process wrote (a
     * dedicated server's) is listed only after this. Nonzero: done (zero: no saves manager yet).
     * Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RefreshSaveList)(void);
    /* The town's workshop repairs the player's truck with the player's money, as its service page
     * does: partObjectId -1 - Repair all (the hull first, then each part, cut to the money); else
     * the repair list's item of that object (the truck's id: its hull; a part's id) at units,
     * nothing when their price is more than the money. The game's own handlers run (no
     * WorkshopServiceEvent). For another truck, make it the player's (SetPlayerVehicleStandIn) with
     * its owner's money first: what the game took is the money gone. Nonzero: run (zero: not a town
     * with a workshop, no player's truck, or no such data). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RepairPlayerTruckInWorkshop)(void* town, int32_t partObjectId, int32_t units);
    /* As AddExtensionTexts, from folder, relative to the extension's data folder (e.g.
     * "text\\override"), in the game's language. Nonzero: the folder has en.xml. Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* AddExtensionTextFolder)(EngineProtocolExtension* self, const char* folder);
    /* The town's workshop serves the player's truck with the player's money, as its service page
     * does (service an EngineProtocolWorkshopService: Repair, Refuel or Recharge): targetObjectId -1
     * - the page's "all" button (Repair all: the hull first, then each part; Refuel all; Recharge
     * all: each gun in order; each cut to the money); else that list's item of the object (Repair:
     * the truck's id - its hull - or a part's; Refuel: the truck's; Recharge: a gun's) at units,
     * nothing when their price is more than the money. The game's own handlers run (no
     * WorkshopServiceEvent). For another truck, make it the player's (SetPlayerVehicleStandIn) with
     * its owner's money first: what the game took is the money gone. Nonzero: run (zero: another
     * service, not a town with a workshop, no player's truck, or no such data). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ServePlayerTruckInWorkshop)(void* town, int32_t service, int32_t targetObjectId,
                                                              int32_t units);
    /* Tests and automation: a key's change given to the game as the player's - into its input
     * plugin's keyboard events as the plugin's own thread puts one there, read with the frame's
     * other keys (the windows, the chat, the driving and KeyboardInputEvent take it as a real
     * key). keyCode: a DirectInput DIK_ code (1 .. 255); pressed: 1 down, 0 up; shift nonzero: as
     * with a Shift key held (what the key types). Nonzero: queued (zero: no input plugin, or its
     * [input] keyboard data missing). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* InjectKeyboardInput)(int32_t keyCode, int32_t pressed, int32_t shift);
    /* Tests and automation: the mouse given as the player's - deltaX, deltaY and wheel added to the
     * next frame's movement (the game's cursor moves by deltaX / deltaY screen pixels, a driving
     * camera turns), buttons (bit n: button n; 0 left, 1 right, 2 middle) held from the next frame
     * on until the next call; both on top of the real mouse's, and MouseInputEvent sees them.
     * Nonzero: done (zero: no input plugin). The cursor itself: layouts' applicationCursor. Game
     * thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* InjectMouseInput)(int32_t deltaX, int32_t deltaY, int32_t wheel, uint32_t buttons);
    /* What a town's shop does to an item it takes, on the object with this id: a vehicle repaired
     * (its health, then each part), a vehicle part's health to its maximum, a gun loaded full (its
     * charge, a full gun's pool); any other object stays as it is. Nonzero: done (zero: no such
     * object, or no such data). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RestoreObjectAsSold)(int32_t objectId);
    /* The object with this id as the game's save writes it (its own SaveToXml: prototype, name,
     * affixes, its class's values and every child it keeps - a truck's parts, guns and trunk), as
     * windows-1251 XML text, into buffer when capacity holds it (no terminating zero). Returns the
     * text's length (above capacity: nothing written, call again with as much room), -1: no such
     * object, or not available (logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SaveObjectXml)(int32_t objectId, char* buffer, int32_t capacity);
    /* A new object made from such text (its first "Object" element) as the save's load makes one,
     * finished as the game's Clone finishes the object it makes from XML (its setup, its
     * activation, and its children's): a new id, the object where the text puts it, named name
     * (null: as the text names it). Returns its id, -1: none made (logged). Game thread, in a
     * level. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* LoadObjectXml)(const char* text, int32_t length, const char* name);
    /* The dialog reply of this name as the game loaded it (data\if\diz\DialogsGlobal.xml and
     * DynamicDialogsGlobal.xml, its RepliesManager): into reply (its texts point into the game's
     * strings, valid while the game runs). Nonzero: found. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetDialogReply)(const char* replyName, EngineProtocolDialogReply* reply);
    /* Runs that reply's result as a conversation with the npc of this object id runs it, where no
     * talk window is open (another game's talk, e.g. a co-op host running a client's reply): the
     * talk window's own Lua functions and tables (the engine data's [dialogs]
     * reply-result-window-functions / -tables: ending the conversation, leaving the town, the
     * fading messages, the music) do nothing meanwhile; without DialogReplyEvent. Nonzero: it ran
     * without an error, or the reply has no result (zero: no such reply or npc, or an error, in the
     * game's log). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RunDialogReplyResult)(int32_t npcObjectId, const char* replyName);
    /* The workshop exchange window run by its own code on a stand-in window that is never shown
     * ([workshop] trade-window-fill / -sum): a window for vehicle as the player's truck, the
     * town's workshop that trades tradedObjectId (the truck for sale, or the cabin or basket on a
     * try-on truck of MakeTradeVehicle; it gives the window's kind) and tradeVehicleObjectId (the
     * truck for sale or the try-on truck), listed as the window's opening lists it. Its id (above
     * 0); 0: not made (logged). Close it with CloseTradeWindow. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* OpenTradeWindow)(void* town, void* vehicle, int32_t tradedObjectId,
                                                   int32_t tradeVehicleObjectId);
    /* What that trade costs now, as the window's refresh sums it with vehicle as the player's
     * truck: the workshop's side at its town's buy prices minus the player's at its sell prices,
     * into *price (below 0: the player gets money). Nonzero: priced; zero: no such window, a truck
     * is gone or an item has no price. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetTradeWindowPrice)(int32_t windowId, void* vehicle, int32_t* price);
    /* That window given up (its lists emptied by the window's own code). Game thread.
     * (since API 1.3) */
    void(ENGINE_PROTOCOL_CALL* CloseTradeWindow)(int32_t windowId);
    /* That window's deal on vehicle, as the window's "deal" runs it: a cabin or basket the
     * exchange with its try-on truck (as ExchangeVehiclePartWith; the try-on truck deleted), a
     * truck the truck deal (as ExchangeVehicle); the trunk items sold are those of the window's
     * opening list. No money changes. Nonzero: done; zero (logged): no such window, or the game's
     * deal did not do it. Close the window after it. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* DealInTradeWindow)(int32_t windowId, void* town, void* vehicle);
    /* A gun slot's window takes a gun or gadget that no window gives (one just made, e.g. by
     * LoadObjectXml of its save, lying in no repository): the object onto vehicle's empty gun or
     * gadget slot slotName (SetPart with it), the very object. Nonzero: on the slot; zero
     * (logged): the slot holds a part, is no gun or gadget slot, the object is no gun or gadget or
     * lies in a repository, or the slot did not take it. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleSlotPart)(void* vehicle, const char* slotName, int32_t partObjectId);
    /* Nonzero: the dialog reply of this name is one of the towns' jobs' dialogs file (config.cfg
     * pathToDynamicDialogs, data\if\diz\DynamicDialogsGlobal.xml), as the game loaded it; the game
     * keeps both dialogs files' replies in one map (GetDialogReply). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsDynamicDialogReply)(const char* replyName);
    /* The player's fire of one gun, for any vehicle (Vehicle::FireGunByPart, [hooks]
     * vehicle-fire-gun): the gun on slotName gets the vehicle's targets, and with fire on it shoots
     * when ready (its rate, its charge) and - a plain gun - when its barrel points at the vehicle's
     * aim point (EngineProtocolLayouts vehicleAimPoint), at most once a frame; fire off stops it.
     * The player's fire gives every gun of its fire groups its order every frame, on or off. Nonzero:
     * the slot holds a part. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* FireVehicleGun)(void* vehicle, const char* slotName, int32_t fire);
    /* Up to amount items of that prototype out of the repository (a trunk, a storage) and removed
     * from the game, as the game's RemoveItemsFromRepository removes them (Repository::RemoveItems:
     * an amount less, an object removed). How many went; -1 (logged): no repository or prototype.
     * Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RemoveRepositoryItems)(void* repository, int32_t prototypeId, int32_t amount);
    /* The vehicle with this id shown, as the game's Lua SetVisible does (its Show: drawn, its
     * collisions on, its sounds, its towed vehicle too), e.g. one loaded from a hidden one's
     * SaveObjectXml; one hidden by SetVehicleHidden is shown by it. Nonzero: done (zero, logged: no
     * such vehicle). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowVehicle)(int32_t objectId);
    /* The width and height (size[0], size[1]) text takes in the window's font, as the game measures
     * a caption before it draws it ((UI system)::MeasureText): one line, or with wrapWidth > 0 and a
     * wrapping window (EngineProtocolLayouts windowWrap) its lines broken at wrapWidth. Nonzero:
     * measured. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* MeasureUiText)(void* window, const char* text, float wrapWidth, float* size);
    /* The object with this id, lying in no repository (e.g. just made by LoadObjectXml), into the
     * repository at its first free place, as a repository window takes an item (the object's item
     * description, Repository::AddItem): the very object, its affixes and condition. Nonzero: done
     * (zero: no such object or repository, or no room - then it lies in none still). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* AddRepositoryObject)(void* repository, int32_t objectId);
    /* The conversation's choices decided here for a talk shown in another game (since API 1.3; see
     * EngineProtocolDialogPlayer): the engine's own pickers, without a conversation window, the
     * conditions about the player answered for player. Each writes reply names (windows-1251) into
     * names (size bytes, zero-terminated) and returns 1 (0: none, or no such npc or reply; -1:
     * names too small). GetDialogHello: the npc's first line, as a conversation's start picks it;
     * GetDialogAnswer: its answer to the player's reply pickName; GetDialogReplies: the player's
     * replies offered after its line lineName, separated by '\n' (returns how many, 0 for none);
     * GetDialogJobLine: the line of that town job (a DynamicQuest object) in its job list (none
     * when the npc offers no town jobs). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* GetDialogHello)(int32_t npcObjectId, const EngineProtocolDialogPlayer* player,
                                                char* names, int32_t size);
    int32_t(ENGINE_PROTOCOL_CALL* GetDialogAnswer)(int32_t npcObjectId, const char* pickName,
                                                 const EngineProtocolDialogPlayer* player, char* names, int32_t size);
    int32_t(ENGINE_PROTOCOL_CALL* GetDialogReplies)(int32_t npcObjectId, const char* lineName,
                                                  const EngineProtocolDialogPlayer* player, char* names, int32_t size);
    int32_t(ENGINE_PROTOCOL_CALL* GetDialogJobLine)(int32_t npcObjectId, int32_t questObjectId,
                                                  const EngineProtocolDialogPlayer* player, char* names, int32_t size);
    /* The conversation with the npc of npcObjectId takes these choices instead of its own (since API
     * 1.3): its first line and its answers are npcLine, the player's replies replyNames ('\n'
     * separated, in order), a town job's line the jobLines entry of that job (none for any other job);
     * no condition runs for that npc meanwhile. Set again for each step of the talk; npcObjectId -1
     * clears it. Nonzero: set (zero: the pickers cannot be patched, logged). Game thread. */
    int32_t(ENGINE_PROTOCOL_CALL* SetDialogSelection)(int32_t npcObjectId, const char* npcLine, const char* replyNames,
                                                    const EngineProtocolDialogJobLine* jobLines, int32_t jobLineCount);
    /* RunDialogReplyResult, and what the result asked of the talk window meanwhile (since API 1.3):
     * EngineProtocolDialogEffect bits in effects (the window's calls still do nothing). */
    int32_t(ENGINE_PROTOCOL_CALL* RunDialogReplyResultEffects)(int32_t npcObjectId, const char* replyName,
                                                             int32_t* effects);
    /* Opens the talk with the npc of this object id as the scripts' StartConversation does (Lua
     * TalkWithNpcDlg:Show: the level's talk window, anywhere, not only where its npcs' buttons are
     * shown), with NpcTalkStartEvent of origin Script. Nonzero: it started (zero, logged: no talk
     * window, no such npc). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowNpcTalk)(int32_t npcObjectId);
    /* The world position (position[3]) of the physics object with this id, as Lua GetPosition gives
     * it; a vehicle hidden by SetVehicleHidden (its physics off: no body) where it was hidden.
     * Nonzero: known (zero: no such object, or no body to read it from - the game's own read
     * would crash). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetPhysicsObjectPosition)(int32_t objectId, float* position);
    /* Nonzero: the town would let the vehicle in by every check of CanTownLetVehicleIn but its
     * place (inside the town's <town>_enter): the town lets the player in, the vehicle is on a
     * friendly side, not dying or removed, in no repository. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* TownWouldLetVehicleIn)(void* town, void* vehicle);
    /* The panel of the inventory, journal and town (MotherPanel, IW_DLG_MOTHER_PANEL): its open page
     * while it is shown (-1: hidden): 3 the inventory, 5 a town's bar, 6 its additional building
     * (market), 7 the town's own page, 0..2 its other pages. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetMotherPanelPage)(void);
    /* Opens that page as the panel's tab buttons open it (7: the town's own page), the panel shown
     * first when it is hidden. Nonzero: done (zero, logged: no panel). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowMotherPanelPage)(int32_t page);
    /* The HUD's horn icon (the player may honk to enter a town) set as the vehicle stands now: on for
     * the town whose <town>_enter contains it, off for the others (null vehicle: all off). The towns
     * set it only as a player-controlled vehicle enters and leaves that location, so a truck removed,
     * replaced or taken over inside it leaves the icon on. Nonzero: done. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RefreshNearbyTownIcon)(void* vehicle);
    /* Nonzero: the player's hand brake is held as its key holds it (the player's vehicle stops by
     * its own brake), whatever the keys do, until zero releases it. Nonzero result: done (zero,
     * logged: not in this game build). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetPlayerHandBrakeHeld)(int32_t held);
    /* The interface's screen: the coordinates of its windows (1024 x 768 in the game's own builds,
     * 1920 x 1080 in a 16:9 interface). Layouts made with CreateUiWindow for 1024 x 768 are mapped
     * onto it. Nonzero: known (zero, 1024 x 768 written: no renderer yet). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiScreenSize)(float* width, float* height);
    /* How many skins a vehicle may wear in this build (skins 0 .. count - 1): its engine data's
     * [workshop] skin-count, 8 in the game's own builds, 16 in the Community Remaster. Any thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetVehicleSkinCount)(void);
    /* The community builds' library.dll holds its log (memory.log) in the game's folder from the
     * game's start to its exit without sharing, and another game started from that folder cannot
     * open it and ends at once: this game's library.dll goes on in memory_client.log (what it wrote
     * so far moved there), memory.log left empty for the other game. Nonzero when another game can
     * open the log now (also in a build without it). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ReleaseCommunityPatchMemoryLog)(void);
    /* The vehicle's god mode (it takes no damage at all) on or off, as the vehicle's own setter does
     * it: a town's entry drive (DriveVehicleOnTownPath entering, the game's own entry) turns it on,
     * and only the player's truck's arrival turns it off again; a vehicle hidden by SetVehicleHidden gets
     * it when shown. Nonzero: done (zero: no such vehicle, not available; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleGodMode)(int32_t objectId, int32_t on);
    /* Zero: the npc's button in a town bar's people list greyed, a click on it starts no talk, and
     * note (in the game's own text encoding, e.g. an EngineTexts text "(Busy)"; null or empty:
     * none) after its caption;
     * nonzero: as the bar makes it (note ignored: the one it got goes). Kept for the buttons the bar
     * makes later (each time its list is filled) until enabled again; an npc's object id is a
     * level's (a level's load gives them out again). Nonzero result: done (zero: not in this game
     * build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetNpcTalkButtonEnabled)(int32_t npcObjectId, int32_t enabled, const char* note);
    /* The vehicle in argb (0xAARRGGBB) on the HUD instead of the colour of its side's relationship:
     * the contour around it as the cursor's target, its name in the target info, its radar mark (the
     * ally truck's picture tinted), and on the level map in the PDA a mark like the player's own (its
     * picture tinted).
     * 0: as the game draws it. Object ids are a level's: the colour stays with the id until set to
     * 0. Nonzero: done (zero: not in this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleHudColor)(int32_t objectId, uint32_t argb);
    /* The player's own nav point of that level set at position (x, y, z) as the level map's nav
     * point button sets it (one per level: it takes the old one's place), or removed (position
     * null). Raises UserNavPointEvent with byApi 1. Nonzero: done (zero: no such point to remove,
     * not added, not in this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetUserNavPoint)(const char* levelName, const float* position);
    /* A model window (class ItemModelWnd or its NpcModelWnd: a town bar's npc portrait; made by
     * CreateUiModelWindow) shows a character: modelName an id of
     * data\models\animmodels.xml (what an npc's ModelName names, e.g. "r1_man"; the game's
     * characters: EngineCharacterModels), skin and cfg as an npc's (the model limits them to its
     * own), from a random idle animation as a bar's npc; an NpcModelWnd goes on with the next idle
     * animation as one ends. The model must be loaded (LoadAnimatedModels); "" clears the window.
     * Nonzero: shown (zero: not a model window, an unknown model, not in this game build; logged).
     * Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowUiModelCharacter)(void* window, const char* modelName, int32_t skin, int32_t cfg);
    /* The skin of a model window's character, as its model limited it (a skin past the model's last
     * one shows the last); -1: not a model window. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiModelSkin)(void* window);
    /* How many skins the character a model window shows has (skins 0 .. count - 1); -1: not a model
     * window, or none shown. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiModelSkinCount)(void* window);
    /* A ComboBoxWnd: an item with text added at the end (its index; -1 when it failed or it is no
     * combo box), all its items removed (nonzero: done), the item of that index selected as shown
     * (nonzero: done; zero for an index out of range), the selected item's index (-1: none). Game
     * thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* AddUiComboBoxItem)(void* comboBox, const char* text);
    int32_t(ENGINE_PROTOCOL_CALL* ClearUiComboBox)(void* comboBox);
    int32_t(ENGINE_PROTOCOL_CALL* SelectUiComboBoxItem)(void* comboBox, int32_t index);
    int32_t(ENGINE_PROTOCOL_CALL* GetUiComboBoxSelection)(void* comboBox);
    /* A model window of className ("NpcModelWnd": a town bar's npc portrait; "ItemModelWnd") made
     * from pattern, a layout's window of class "ModelWnd" (its place, look and ModelTranslation,
     * ModelRotation, ModelScale), as the game's dialogs make theirs: added to the pattern's parent
     * in front of it, the model resting where the pattern puts it (ShowUiModelCharacter). A layout
     * cannot hold such a window itself. Null when it failed (logged). Game thread. (since API 1.3) */
    void*(ENGINE_PROTOCOL_CALL* CreateUiModelWindow)(void* pattern, const char* className);
    /* Takes child out of parent (it is not drawn there; AddUiChildWindow may add it to another
     * window). Nonzero: done (zero: not its child). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* RemoveUiChildWindow)(void* parent, void* child);
    /* Loads the animated models of these ids (data\models\animmodels.xml, e.g. the characters of
     * EngineCharacterModels) that are not loaded, as a level's servers file loads its own, keeping
     * every loaded model (no model window's model freed, no index of a level's objects changed); a
     * short wait while their files load. A level loads only the models its map names (the main
     * menu's only those of its scene), and its load keeps only those: load them again after one.
     * How many were loaded; -1: they cannot be (logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* LoadAnimatedModels)(const char* const* modelNames, int32_t count);
    /* Nonzero: the animated model of this id (data\models\animmodels.xml) is loaded, so a model
     * window can show it. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* IsAnimatedModelLoaded)(const char* modelName);
    /* The parts of the character a model window shows: their number (-1: no character), and each
     * one's variant count into counts, up to capacity. Its skin is a number with a digit per part,
     * the first part's the most significant: skin s < the last part's count picks that part's
     * variant s (an npc's skins). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiModelSkinParts)(void* window, int32_t* counts, int32_t capacity);
    /* A StringsListBoxWnd's item of that index selected (nonzero: done; zero for an index out of
     * range). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SelectUiListBoxItem)(void* listBox, int32_t index);
    /* Every sound of the game (music, speech, effects) at scale (0..1) of the volumes the player's
     * options give them, set as the options' sound page sets them (the options keep theirs). While
     * headless (SetHeadless) the game stays silent and takes the scale when it is shown again.
     * Nonzero: set (zero: no sound system yet). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetSoundVolumeScale)(float scale);
    /* Makes the player profile of that name (data\profiles\<name>, the game's codepage) the one in
     * use, as the main menu's Change Profile dialog's Select does: the one in use is saved first.
     * Nonzero: that profile is in use (zero: no such profile, no profiles yet). Game thread. (since
     * API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetProfile)(const char* name);
    /* That square of the level's grid on the level map shown as the game shows the one the player
     * drives to (MapCellOpenedEvent does not tell it); the level's grid made when it has none, which
     * needs the level's size (known once that level was loaded in this game). Nonzero: it was
     * hidden and is shown (zero: already shown, no such square or grid, not in this game build).
     * Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* OpenMapCell)(const char* levelName, int32_t cell);
    /* The index-th level (0, 1, ...) of the level map's grids: its name into levelName (at most
     * levelNameCapacity bytes with the zero) and its squares into cells (1 shown, 0 hidden; at most
     * cellCapacity). The level's square count (more than cellCapacity: not all written), -1 past
     * the last level. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetMapCells)(int32_t index, char* levelName, int32_t levelNameCapacity, uint8_t* cells,
                                               int32_t cellCapacity);
    /* A line of the fading messages' list (the left side: money, items, "Game saved"): the game's
     * text of that string id (e.g. "fm_player_add_money") with its %1d, %2d, ... filled from count
     * numbers, as Lua AddFadingMsgByStrIdFormatted adds it. Nonzero: added (zero: no UI yet, not in
     * this game build). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* AddFadingMessageById)(const char* textId, const int32_t* numbers, int32_t count);
    /* A turret (class StaticAutoGun) controlled (nonzero): its update runs only the physics
     * object's base update - no target search, no aiming, no firing of its own; its gun
     * (GetStaticAutoGunGun) turns and fires only as the extension tells it. Not controlled: the
     * game's own update again. Nonzero: done (zero: not in this game build; logged). Game thread.
     * (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* SetStaticAutoGunControlled)(void* turret, int32_t controlled);
    /* The turret's gun (its part "CANNON", a Gun); null once its death took it off. Game thread.
     * (since API 1.3) */
    void*(ENGINE_PROTOCOL_CALL* GetStaticAutoGunGun)(void* turret);
    /* The physics object with this id turned to rotation (quaternion x, y, z, w) and put at
     * position (its world position, as GetPhysicsObjectPosition gives it), its velocities 0, and
     * with freeze (nonzero) its body put to sleep until something pushes or hits it: a vehicle
     * through its class's own functions (its wheels go with it), any other through the physics
     * objects' own (a resting chest stays at position, not on the ground). Nonzero: done (zero:
     * no physics object, not in this game build - logged -, or its physics is off for now, e.g. a
     * vehicle far from the player's). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* PlacePhysicsObject)(int32_t objectId, const float* position, const float* rotation,
                                                      int32_t freeze);
    /* The turret's own damage with that amount and source (-1: none): its health lowered, the
     * source its last damage source, its death at health 0 - as a hit does, without
     * StaticAutoGunDamageEvent. Nonzero: done. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* DamageStaticAutoGun)(void* turret, float amount, int32_t damageSourceObjectId);
    /* One shot of that BulletLauncher (or, since API 1.25, launcher whose shell flies: GunShotEvent)
     * through the game's own TryShoot (its ammunition and charge as the game counts them; the wait of its
     * firing rate is waived: the caller paces the shots) from muzzle along exactly direction (no spread
     * is added: GunShotEvent's has it; a MinePusher's mine lies behind its truck, moved by muzzle's
     * offset from the gun's own muzzle). targets, a BulletLauncher's only: vehicles its ray
     * hits as they were then (count of them; null / 0: everything as it is) - no vehicle is moved:
     * the ray is tried against each one's parts and wheels placed relative to the vehicle as it was, and the
     * nearest contact of those and of the rest the ray meets goes through the game's own hit.
     * GunShotEvent tells it with byApi 1. Nonzero: shot (zero: no such gun, it cannot shoot now, not
     * in this game build, or called while another FireGunShot runs - a GunShotEvent listener of its
     * shot; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* FireGunShot)(int32_t gunObjectId, const float* muzzle, const float* direction,
                                               const EngineProtocolShotRewindTarget* targets, int32_t count);
    /* A gun's muzzle and its barrel's direction (3 floats each): where its next shot leaves from, and
     * along what before the spread. Nonzero: written (zero: no such gun). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetGunMuzzle)(int32_t gunObjectId, float* muzzle, float* direction);
    /* The index-th gun of a CompoundGun (GunShotEvent's memberIndex), or the gun itself for index 0 of
     * a plain gun: its object id, -1: none. Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetGunMember)(int32_t gunObjectId, int32_t index);
    /* A physics object's rotation (x, y, z, w), its main body's as Lua GetRotation gives it.
     * Nonzero: written (zero: no such object, or it has no body). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* GetPhysicsObjectRotation)(int32_t objectId, float* rotation);
    /* The vehicle's shot wheels: bit N, its wheel at index N (the first 32; a wheel that broke off is
     * not set). 0: none, or no such vehicle. Game thread. (since API 1.3) */
    uint32_t(ENGINE_PROTOCOL_CALL* GetVehicleBrokenWheels)(int32_t vehicleObjectId);
    /* Breaks the vehicle's wheel at that index through the game's own Wheel::Break (its effect, its
     * model's state), not raising VehicleWheelBrokenEvent. Nonzero: done (zero: no such vehicle or
     * wheel, not in this game build; logged). Game thread. (since API 1.3) */
    int32_t(ENGINE_PROTOCOL_CALL* BreakVehicleWheel)(int32_t vehicleObjectId, int32_t wheelIndex);
    /* How many texture sets the character a model window shows has (the skins of ShowUiModelCharacter
     * are 0 .. count - 1); -1: not a model window, or none shown. Game thread. (since API 1.4) */
    int32_t(ENGINE_PROTOCOL_CALL* GetUiModelTextureSetCount)(void* window);
    /* A ButtonWnd drawn pressed (nonzero) or not, as the mouse leaves it while held down; the mouse's
     * next press and release on it changes this too. Game thread. (since API 1.5) */
    void(ENGINE_PROTOCOL_CALL* SetUiButtonPressed)(void* button, int32_t pressed);
    /* Renames the profile in use, its folder too. The name follows the rules of the game's New Profile
     * window. One of EngineProtocolProfileRename. Main menu only: a level uses the profile's folder.
     * Game thread. (since API 1.5) */
    int32_t(ENGINE_PROTOCOL_CALL* RenameProfile)(const char* name);

    /* The end of the player's entry into the town again, its truck already inside: the town's window,
     * the camera at the town in its mode, the gate fully open. For a player a cutscene took out of its
     * town's window. Game thread. (since API 1.6) */
    int32_t(ENGINE_PROTOCOL_CALL* ReturnPlayerToTown)(void* town);

    /* The pane a window is drawn with, by its name in the frames file. Game thread. (since API 1.8) */
    void(ENGINE_PROTOCOL_CALL* SetUiWindowPane)(void* window, const char* paneName);
    /* The pane an npc's talk button gets when SetNpcTalkButtonEnabled greys it. (since API 1.8) */
    void(ENGINE_PROTOCOL_CALL* SetNpcTalkButtonDisabledPane)(const char* paneName);

    /* The camera's mode, when it is a town's, back to driving's: for a level loaded with the truck inside a
     * town, which a level's load does not reset. Nonzero when it was changed. Game thread. (since API 1.9) */
    int32_t(ENGINE_PROTOCOL_CALL* ResetTownCameraMode)(void);

    /* Only the camera of ReturnPlayerToTown: at the town, in the town's mode, turned at the truck; no window.
     * For a player whose window must wait (a talk shown). Game thread. (since API 1.10) */
    int32_t(ENGINE_PROTOCOL_CALL* PutCameraAtTown)(void* town);

    /* Nonzero: the window's next hide ends at once, without its layout's hide animation, until this is
     * cleared. Game thread. (since API 1.11) */
    void(ENGINE_PROTOCOL_CALL* SetUiWindowHideAnimationSkipped)(void* window, int32_t skipped);
    /* Zero: the game stops burning its player's truck's fuel in its update, so the fuel changes only
     * by what writes it (SetVehicleFuel, a workshop's refuel, a script); BurnVehicleFuel burns nothing
     * then too. Nonzero (as the game starts): it burns. Returns nonzero when it took effect (zero: the
     * engine could not be patched; logged). Game thread. (since API 1.12) */
    int32_t(ENGINE_PROTOCOL_CALL* SetPlayerFuelBurn)(int32_t burns);
    /* The radius of a location's sphere (the scene's Radius); 0 when it has no geometry. Game thread.
     * (since API 1.13) */
    float(ENGINE_PROTOCOL_CALL* GetLocationRadius)(uintptr_t location);
    /* Zero: the cinematic's line skip key (IM_CINEMATIC_SKIP_MSG) does nothing. Nonzero (as the game
     * starts): it ends the shown line, which shortens the cinematic. Returns nonzero when it took effect
     * (zero: the engine could not be patched; logged). Game thread. (since API 1.15) */
    int32_t(ENGINE_PROTOCOL_CALL* SetCinematicLineSkip)(int32_t enabled);
    /* Nonzero: a story's cinematic does not end by itself: its last camera item waits at its path's end
     * once it has played (CinematicEvent EndHeld), until SkipCinematic or until this is cleared; cleared, it
     * ends as it would have. Game thread. (since API 1.15) */
    void(ENGINE_PROTOCOL_CALL* SetCinematicEndHeld)(int32_t held);
    /* Nonzero: another game decides the job: its kind's update and messages do
     * nothing here (a hunt's clock runs on, for its window; its end is DynamicQuestFinishEvent's), and when
     * done it shows no money line. A job that leaves the game forgets it. Nonzero returned: kept (zero: no
     * such job, or a patch failed; logged). Game thread. (since API 1.16) */
    int32_t(ENGINE_PROTOCOL_CALL* SetDynamicQuestLogicDisabled)(int32_t questId, int32_t disabled);
    /* As the hirer's turning enemy fails a taken job, its failure message too (DynamicQuestStatusEvent).
     * Nonzero when it is failed now. Game thread. (since API 1.16) */
    int32_t(ENGINE_PROTOCOL_CALL* FailDynamicQuest)(int32_t questId);
    /* Nonzero: the team a taken convoy made stays in the game while it has no vehicle (the game removes
     * such a team at once); zero: the game's rule again. Nonzero returned: done (zero: no convoy, or
     * no team of its own yet or any more). Game thread. (since API 1.17) */
    int32_t(ENGINE_PROTOCOL_CALL* SetConvoyTeamKept)(int32_t questId, int32_t kept);
    /* Runs the game's routine that gets a stuck truck out, on this vehicle, now. Nonzero: it ran (zero: no
     * vehicle, or it has no physics body). Game thread. (since API 1.18) */
    int32_t(ENGINE_PROTOCOL_CALL* GetVehicleUnstuck)(int32_t objectId);
    /* Places the marks of the player's truck and the coloured vehicles (SetVehicleHudColor) on the level map
     * again while it is shown; nothing when it is not. The game does it only as the map is shown: for a world
     * that runs behind the map, call it each level tick. Zero: not available (logged once). Game thread. (since API 1.19) */
    int32_t(ENGINE_PROTOCOL_CALL* UpdateShownLevelMap)(void);
    /* Zero: the physics object collides with nothing (no contact with any other object, the ground
     * neither); nonzero: as the game makes it again. Zero returned: not done (no physics object, logged).
     * The object stays so until set back or removed (its level unloaded too). Game thread. (since API 1.20) */
    int32_t(ENGINE_PROTOCOL_CALL* SetPhysicsObjectSolid)(int32_t objectId, int32_t solid);
    /* The interface's notice of the object's death, sent as the game's own death (Obj::SetDead) sends it,
     * for an object flagged dead whose death did not run in this game (one made from a serialized or
     * saved copy, its flags as they were): the interface's lists that its creation filled - the radar's
     * marks - lose it. Nothing else of a death (no game event). Nonzero: sent (zero: no such object, not
     * flagged dead, not in this game build). Game thread. (since API 1.22) */
    int32_t(ENGINE_PROTOCOL_CALL* SendObjectDeadNotice)(int32_t objectId);
    /* The index-th town with prices in the level map (over the levels of the map's grids, GetMapCells' order): its
     * level's and its name (capacities with the terminating 0) and up to capacity of its prices. Returns how
     * many prices it has, -1 past the last town. Game thread. (since API 1.23) */
    int32_t(ENGINE_PROTOCOL_CALL* GetTownPrices)(int32_t index, char* levelName, int32_t levelNameCapacity, char* townName,
                                                int32_t townNameCapacity, EngineProtocolTownPrice* prices, int32_t capacity);
    /* The town's prices in the level map as these, as the game keeps them when the player leaves it (the old ones
     * gone; no TownPricesRecordedEvent). Nonzero: kept (zero: no map info of that town here; logged). Game
     * thread. (since API 1.23) */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownPrices)(const char* levelName, const char* townName,
                                                const EngineProtocolTownPrice* prices, int32_t count);
    /* TakeFromChests, also giving up to capacity of the ids of the item objects it took (in the game's order).
     * (since API 1.23) */
    int32_t(ENGINE_PROTOCOL_CALL* TakeFromChestsTaken)(void* vehicle, int32_t* groundCount, int32_t* takenIds,
                                                      int32_t capacity);
    /* The fading lines the player's "take" shows: an item of that prototype taken (its shown name, without an
     * item's affixes), and the trunk full (with the inventory key). Nonzero: shown. Game thread. (since API 1.23) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowItemPickupMessage)(int32_t prototypeId);
    int32_t(ENGINE_PROTOCOL_CALL* ShowItemsLeftMessage)(void);
    /* The journal's histories (kind EngineProtocolJournalEntryKind_History: each its text id and the game
     * time it was added at) or books (_Book) as the game's save writes them: the game's own XML of that
     * list (windows-1251). Written into buffer when capacity holds it; its length (a null buffer: only the
     * length), -1 when it cannot be read (no interface yet; logged). Game thread. (since API 1.24) */
    int32_t(ENGINE_PROTOCOL_CALL* SaveJournalXml)(EngineProtocolJournalEntryKind kind, char* buffer, int32_t capacity);
    /* Such text read back as the game's load reads it: the list's records replaced by the text's, added
     * silently (no "new book" message) and raising no JournalEntryEvent. Nonzero: loaded (zero: logged).
     * Game thread. (since API 1.24) */
    int32_t(ENGINE_PROTOCOL_CALL* LoadJournalXml)(EngineProtocolJournalEntryKind kind, const char* text, int32_t length);
    /* A gun's target object, the game's own setter (the player's fire gives a RocketLauncher the truck's
     * locked target this way): its next rocket steers toward that object (-1: none, it flies straight).
     * Nonzero: set (zero: no such gun). Game thread. (since API 1.25) */
    int32_t(ENGINE_PROTOCOL_CALL* SetGunTargetObject)(int32_t gunObjectId, int32_t targetObjectId);
    /* Vehicles a caravan's or vagabonds' team waiting for the player to move out (it then removes its vehicles,
     * unseen) also waits to be far from, as from the player's truck: while one of them is near it removes none.
     * count 0: none (the game's own rule). Nonzero: set (zero: the team's update cannot be patched; logged).
     * Game thread. (since API 1.26) */
    int32_t(ENGINE_PROTOCOL_CALL* SetMoveOutWatchers)(const int32_t* objectIds, int32_t count);
    /* A prototype marked "Abstract" in its XML (a base other prototypes copy, never an object of its own?).
     * Nonzero: abstract; zero for an unknown id too. (since API 1.27) */
    int32_t(ENGINE_PROTOCOL_CALL* IsPrototypeAbstract)(int32_t prototypeId);
    /* The game's own rule of a part for a vehicle, for one slot: the vehicle has the slot now and the part
     * prototype (a VehiclePart, not abstract) is of the resource type the slot takes. Nonzero: it fits.
     * Game thread. (since API 1.27) */
    int32_t(ENGINE_PROTOCOL_CALL* PartFitsVehicleSlot)(int32_t vehicleObjectId, const char* slotName,
                                                       int32_t partPrototypeId);
    /* A prototype's "ParentPrototype" (empty: none), and the name of its resource type (e.g. "SMALL_GUN",
     * data\gamedata\resourcetypes.xml): written with its terminating zero, cut to capacity - 1 bytes; its whole
     * length (capacity or more: cut), -1 for an unknown id. (since API 1.27) */
    int32_t(ENGINE_PROTOCOL_CALL* GetPrototypeParentName)(int32_t prototypeId, char* buffer, int32_t capacity);
    int32_t(ENGINE_PROTOCOL_CALL* GetPrototypeResourceTypeName)(int32_t prototypeId, char* buffer, int32_t capacity);
    /* The object is one the player's rocket lock takes and keeps, by the object alone: a vehicle or a turret,
     * not flagged as one a town's horn ignores, in no repository (the lock's screen test is the player's view
     * and is not made). Nonzero: it is. Game thread. (since API 1.28) */
    int32_t(ENGINE_PROTOCOL_CALL* IsLockableTarget)(int32_t objectId);
    /* How long the player's cursor must rest on a vehicle for the rocket lock to take it, in seconds
     * (globalproperties.xml LockTimeout); below 0 when this game build does not tell it. (since API 1.28) */
    float(ENGINE_PROTOCOL_CALL* GetRocketLockTimeout)(void);
    /* The speed the vehicle's engine drives it to, in m/s, as the game reckons it (its cabin's MaxSpeed, at
     * most a limit an AI's path set; a player-controlled one without fuel the global MaxSpeedWithNoFuel);
     * below 0 when this game build does not tell it. The vehicle must have its chassis. Game thread.
     * (since API 1.28) */
    float(ENGINE_PROTOCOL_CALL* GetVehicleTopSpeed)(void* vehicle);
    /* A digit window (ElectronicDigitalWnd: a number in the game's digit pictures, as the radar's distances and the
     * speedometer's speed show theirs) made from pattern, a layout's window, as the radar makes its distance lines:
     * in the pattern's parent, with the pattern's place, look, textColor (its digits' colour) and animations, the
     * pattern itself deleted; the pattern's ImageWnd siblings named <the pattern's name>_0, _1, ... become its
     * places, left to right. largeSymbols nonzero: the large digit pictures, else the small ones (the radar's). Null
     * when it failed (logged). Game thread. (since API 1.29) */
    void*(ENGINE_PROTOCOL_CALL* CreateUiDigitalWindow)(void* pattern, int32_t largeSymbols);
    /* A digit window shows number in its first width places, the places left of it blank, as the radar shows a
     * distance; a negative number: every place blank. Nonzero: shown (zero: not a digit window, or the number is
     * longer than width, which cuts it). Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetUiDigitalWindowNumber)(void* window, int32_t number, int32_t width);
    /* Plays a window's layout animation, AnimationOnShow (show nonzero) or AnimationOnHide, as the radar slides its
     * distance lines out and back: the window stays a child of its parent and ends at the animation's end point (at
     * once while it is not on the screen), whatever the layout's animationEnabled says. Game thread.
     * (since API 1.29) */
    void(ENGINE_PROTOCOL_CALL* PlayUiWindowAnimation)(void* window, int32_t show);
    /* A digit window's places drawn in that colour (ARGB; the layout's textColor until then), as the game colours
     * them. Nonzero: done (zero: not a digit window). Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetUiDigitalWindowColor)(void* window, uint32_t argb);
    /* A window's picture from that file (a path from the game's folder, as a layout's backimage), through the
     * window's own SetBackImage. Nonzero: loaded. Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetUiWindowBackImage)(void* window, const char* file);
    /* A listener (AddListener's id) switched off (enabled zero: not called) and on again; AddListener's is on. An
     * event whose listeners are all off has none, as before its first one: its hook stays installed and calls the
     * engine's function as it is. Nonzero: a listener of that id exists. Any thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetListenerEnabled)(int32_t listenerId, int32_t enabled);
    /* Whether the location holds the object: it entered and has not left (the location's own set, filled as
     * objects enter, every object). Nonzero: inside. Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* LocationContainsObject)(uintptr_t location, int32_t objectId);
    /* The game goes on while its window is not active (nonzero: its update and its message pump run every frame, as
     * with an active window), or stops again as the game does (zero). What ApplyTestPatch made run for good stays.
     * Nonzero: done. Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetRunWhileInactive)(int32_t run);
    /* An item tooltip's (ItemInfoWnd) lines, top to bottom: their count (zero: not an item tooltip). Game thread.
     * (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* GetItemInfoLineCount)(void* window);
    /* Its line at index: *kind what it tells (EngineProtocolItemInfoLine), *text its text (valid until the line
     * changes). Nonzero: there is one. Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* GetItemInfoLine)(void* window, int32_t index, int32_t* kind, const char** text);
    /* Its line at index gets this text and is measured again, as the tooltip's own refresh does. A colour tag in it,
     * "@AARRGGBB", draws the text after it in that colour. Nonzero: done. Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetItemInfoLineText)(void* window, int32_t index, const char* text);
    /* The tooltip shows the item of an item slot (VehiclePartWnd, GadgetWnd, RepositoryItemWnd), as the slot's own
     * mouse-over has the game's tooltip show it: its lines made anew (ItemInfoFilledEvent). Nonzero: done (zero: not
     * an item tooltip or an item slot, or the slot is empty). Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* ShowItemInfoOfSlot)(void* window, void* slot);
    /* Two item tooltips side by side: right is drawn at left's right edge (its top where its own would be), and
     * near the screen's right edge left moves left so both fit; each still sizes itself, left follows the cursor as
     * the game places its tooltip. Null left or right: no pair. Game thread. (since API 1.29) */
    void(ENGINE_PROTOCOL_CALL* PairItemInfoWindows)(void* left, void* right);
    /* An item slot's highlight frame: the frames file's pane (its frameDown) the slot is framed with while it is
     * highlighted (ItemSlotHighlightEvent) and while an item is dragged over it. Nonzero: done (zero: not an item
     * slot). Game thread. (since API 1.29) */
    int32_t(ENGINE_PROTOCOL_CALL* SetItemSlotHighlightPane)(void* slot, const char* paneName);
    /* Saves the game as the game's own autosave does (SaveGameRequest is not raised): into the folder the game names
     * for a new autosave of the current profile, as a quick save, with description in the save list. Nonzero: saved.
     * Game thread, as SaveGame. (since API 1.30) */
    int32_t(ENGINE_PROTOCOL_CALL* AutoSaveGame)(const char* description);
    /* Saves the game as the save window does into its empty slot (SaveGameRequest is not raised): into the folder the
     * game names for a new save of the current profile, with description in the save list. Nonzero: saved. Game
     * thread, as SaveGame. (since API 1.31) */
    int32_t(ENGINE_PROTOCOL_CALL* SaveNewGame)(const char* description);
    /* Deletes the current profile's saved game of that folder name (e.g. "00000003") as the load window's Delete does,
     * then reads the save list again as RefreshSaveList. Nonzero: deleted. Game thread. (since API 1.31) */
    int32_t(ENGINE_PROTOCOL_CALL* DeleteSavedGame)(const char* saveName);
    /* Gives the vehicle an item object lying in no repository (e.g. just made by LoadObjectXml) as the game's Lua
     * AddObjectToRepository does (Vehicle::AddObject): into its cargo at the first free place, else onto its ground
     * and into the game's box by it (RepositoryOverflowEvent; RepositoryItemsChangeEvent is not raised). Nonzero: one
     * of them took it. Game thread. (since API 1.33) */
    int32_t(ENGINE_PROTOCOL_CALL* AddVehicleObject)(void* vehicle, int32_t objectId);
    /* The AI neither sees the vehicle nor takes it as a target, and stops firing at it (nonzero), as at a hidden one
     * (SetVehicleHidden), or does again (zero). It ends with the vehicle. Nonzero: done (zero: no such vehicle, or
     * not available; logged). Game thread. (since API 1.35) */
    int32_t(ENGINE_PROTOCOL_CALL* SetVehicleAiIgnored)(int32_t objectId, int32_t ignored);
    /* The inventory window's ground of vehicle (any truck) filled as the game's window opening fills it: the chests
     * the game finds near the vehicle (Vehicle::FillGround, its taking sphere: the prototype's TakingRadius) give
     * their items to its ground repository, listed there (EngineRepository::GetChestIds). Only an empty ground,
     * and not while removed objects wait for their deletion (IsRemovingObjects). Nonzero: done (zero: it cannot;
     * logged). Game thread. (since API 1.36) */
    int32_t(ENGINE_PROTOCOL_CALL* FillVehicleGround)(void* vehicle);
    /* Whether the leave of that town (its object name) of that level asks the level's scripts: the town dialog's
     * list (Lua SetConditionalClosingForTown, saved with the game): its leave button raises the town's leave
     * question (GE_TOWN_CONDITIONAL_CLOSING, TownLeaveAskedEvent) instead of leaving. 1 asks, 0 not, -1 the dialog
     * is not there or not set up (logged). Game thread. (since API 1.37) */
    int32_t(ENGINE_PROTOCOL_CALL* IsTownLeaveAsked)(const char* townName, const char* levelName);
    /* ... set (nonzero) or cleared as SetConditionalClosingForTown does. Nonzero: done or so already (zero: it
     * cannot; logged). Game thread. (since API 1.37) */
    int32_t(ENGINE_PROTOCOL_CALL* SetTownLeaveAsked)(const char* townName, const char* levelName, int32_t asked);
    /* A cinematic line's record (CinemaPanel:AddMessage's id; a level's strings.xml): its time, seconds (the cinema
     * panel shows it at least that long; the record's -1 as the panel takes it, 10), and its voice's file (a game
     * path; empty: none) into voice, at most capacity bytes with the closing 0. Nonzero: found (zero: no such line,
     * or not available; logged). Game thread. (since API 1.38) */
    int32_t(ENGINE_PROTOCOL_CALL* GetCinematicLine)(int32_t lineId, float* time, char* voice, int32_t capacity);
    /* Nonzero: a trigger's script runs on a Lua thread of its own and may pause at a message box (MessageBoxEvent's
     * pausable; its result EngineProtocolMessageBoxResult_Pause) while the game goes on; zero: every script runs as
     * the game runs it, the paused ones dropped. A level's load drops them too. Nonzero: done (zero: this build's
     * engine data cannot; errorless off). Game thread. (since API 1.38) */
    int32_t(ENGINE_PROTOCOL_CALL* SetScriptPausing)(int32_t enabled);
    /* The paused script (TriggerScriptFinishedEvent's pausedScript) goes on from its message box, whose call returns
     * answer (1 yes / ok, 2 no): TriggerScriptEvent (resumedScript) before, TriggerScriptFinishedEvent (pausedScript
     * again when it pauses at another box) after. Nonzero: it ran (zero: no such script, its trigger is gone - the
     * script dropped -, or called inside a script). Game thread. (since API 1.38) */
    int32_t(ENGINE_PROTOCOL_CALL* ResumeScript)(int32_t script, int32_t answer);
    /* The paused script is forgotten, the rest of it not run. Nonzero: it waited. Game thread. (since API 1.38) */
    int32_t(ENGINE_PROTOCOL_CALL* DropScript)(int32_t script);
    /* The object out of the repository it lies in (kept, lying in none) and the replacement, lying in none, into that
     * repository in its stead (its first free place, as a window takes an item): an item swapped for another where
     * there is no room for both, e.g. a full trunk. Nonzero: done (the object lies in none now); zero: the object lies
     * in none, or the replacement does not fit (the object is back in the repository). Game thread. (since API 1.39) */
    int32_t(ENGINE_PROTOCOL_CALL* ReplaceRepositoryObject)(int32_t objectId, int32_t replacementId);
    /* The checksum of the engine types' layout this EngineProtocol was built with (EngineTypes::layoutHash): the SDK
     * compiles the engine types into an extension, which reads the engine's fields at their offsets, so an extension
     * built with another layout does not start. (since API 1.40) */
    uint32_t engineTypesHash;
    /* Runs the game's deletion pass now, as the server's update does once a frame: the objects removed and not deleted
     * yet (IsRemovingObjects) are deleted. Zero: not run (the objects' update is running: it walks them). Game thread,
     * outside the level's tick. (since API 1.41) */
    int32_t(ENGINE_PROTOCOL_CALL* DeleteRemovedObjects)(void);
    /* The prototype name of the box a full repository makes for what did not fit (a full trunk's overflow) and the
     * game's scripts make for given items (AddPlayerItemsWithBox), as the running build holds it. (since API 1.42) */
    const char*(ENGINE_PROTOCOL_CALL* GetOverflowChestPrototype)(void);
    /* The file RedirectGameFile made the engine open in place of name: written with its terminating zero, cut to
     * capacity - 1 bytes; its whole length (capacity or more: cut), 0 when name is not redirected. (since API 1.43) */
    int32_t(ENGINE_PROTOCOL_CALL* GetGameFileRedirect)(const char* name, char* buffer, int32_t capacity);
    /* The inventory windows that show the vehicle's slots and trunk (the player's and the workshop's) make their cells
     * anew from what it holds now, as they do when the player's truck changes: call it after changing the trunk or
     * the parts of a vehicle such a window may show, as no cell may name an object that left (a cell's draw reads
     * its object unchecked). Nonzero: done, or no window shows the vehicle; zero: not now, an item is being dragged
     * (call it again after the drag). Game thread. (since API 1.44) */
    int32_t(ENGINE_PROTOCOL_CALL* RefreshInventoryTruckWindows)(void* vehicle);
    /* Nonzero: the object is the town's own offer, one of the objects its workshops list as their storages'
     * original ones - what the level's file put there, kept by the saves; a part or truck a player sold is none.
     * The game takes the others out of the storages when it loads the level again. Game thread. (since API 1.44) */
    int32_t(ENGINE_PROTOCOL_CALL* IsTownOriginalObject)(void* town, int32_t objectId);
    /* The replacement takes the object's place in that list (a new one of the offer in place of one bought), so the
     * saves keep it as the town's own. Nonzero: done; zero: the object is not listed. Game thread. (since API 1.44) */
    int32_t(ENGINE_PROTOCOL_CALL* ReplaceTownOriginalObject)(void* town, int32_t objectId, int32_t replacementId);
    /* Every window that lists the repository's items (a shop page's view of a town's storage, the inventory window's
     * ground) makes its cells anew from what it holds now, as the page gives the view its storage: call it after
     * changing a repository such a window may show (a removed object's cell would be drawn past its deletion).
     * Nonzero: done, or no window shows it; zero: not now, an item is being dragged (call it again after the drag).
     * Game thread. (since API 1.44) */
    int32_t(ENGINE_PROTOCOL_CALL* RefreshRepositoryViews)(void* repository);
    /* An object lying in a repository whose parent is a chest (the take keeps the id of the chest it took an item
     * from) becomes one of no chest, as a chest's release leaves an item it takes back. A vehicle's ground put back
     * (CloseVehicleGround) boxes only items of no chest or of a chest the ground lists: one of another chest stays on
     * the ground. Nonzero: done; zero: it lies in no repository, or its parent is no chest. Game thread.
     * (since API 1.45) */
    int32_t(ENGINE_PROTOCOL_CALL* ForgetObjectChest)(int32_t objectId);
    /* A truck's cabin gadgets: the cabin's prototype numbers its gadget slots (no part slot names them, a vehicle's
     * part functions do not see them). Up to capacity of them in slot order: each one's slot and object id. How many;
     * -1: not a vehicle. Game thread. (since API 1.47) */
    int32_t(ENGINE_PROTOCOL_CALL* GetVehicleGadgets)(void* vehicle, int32_t* slots, int32_t* objectIds, int32_t capacity);
    /* The gadget slot's window gives vehicle's gadget in slot, as the game's window does (the gadget's change of the
     * vehicle undone), to repository's first free place; repository null: it lies in none (the caller removes it or
     * puts it elsewhere). Its object id; -1 (logged) when the slot holds none or the repository has no room (then it
     * stays). Game thread. (since API 1.47) */
    int32_t(ENGINE_PROTOCOL_CALL* TakeVehicleGadget)(void* vehicle, int32_t slot, void* repository);
    /* ... and the other way, as the slot's window takes one (the game's AddGadget: only a slot of the cabin that takes
     * that gadget): gadgetObjectId, lying in repository (null: in none, e.g. just made by LoadObjectXml), into
     * vehicle's empty gadget slot. Nonzero: done; zero (logged): no gadget there, the slot holds one or does not take
     * it (then it is back where it lay). Game thread. (since API 1.47) */
    int32_t(ENGINE_PROTOCOL_CALL* PutVehicleGadget)(void* vehicle, int32_t slot, void* repository,
                                                    int32_t gadgetObjectId);
    /* The game's crash files (exceptions\<exe name><n>.log, .dmp, _game.log, named at start-up with the first number
     * free then) of this process named <exe name><suffix><n>..., numbered on their own: two processes of one game
     * folder (a dedicated server and the game that started it) otherwise take the same number, and the second crash's
     * files replace the first's. Nonzero: done; zero (logged): the names are not the game's form or do not fit. Any
     * thread, before a crash. (since API 1.48) */
    int32_t(ENGINE_PROTOCOL_CALL* SetCrashFilesSuffix)(const char* suffix);
    /* The world's cells on the screen, where the game spawns no infection zone's gang and no wanderer: set for these
     * views (count of them, none: no cell on the screen) in place of the last drawn frame's, until the next call or
     * the next drawn frame. Each sees the cells within the game's view distance (its draw's rings) of its place whose
     * square reaches within its half angle. For a game whose draw does not show its players' views: a headless one
     * draws no frame and marks no cell. Nonzero: done; zero: no level's world. Game thread. (since API 1.49) */
    int32_t(ENGINE_PROTOCOL_CALL* SetCellsOnScreen)(const EngineProtocolCameraView* views, uint32_t count);
    /* A boss's object (as BossDamageEvent names them) takes this damage through its own Damage, as a hit gives it -
     * health, its parts' damage groups, a death and what the death does - without BossDamageEvent. Nonzero: done;
     * zero: not a boss's object. Game thread. (since API 1.50) */
    int32_t(ENGINE_PROTOCOL_CALL* ReplayBossDamage)(void* object, const EngineProtocolBossDamage* damage);
    /* The part in slot partName of a boss object plays that action of its model, as the boss's own logic plays it,
     * without BossActionEvent. Nonzero: done; zero: not a boss object or no such part. Game thread. (since API 1.51) */
    int32_t(ENGINE_PROTOCOL_CALL* PlayBossAction)(void* object, const char* partName, int32_t action, int32_t force);
    /* A boss's load (BossMetalArmLoad) explodes as its own explosion does - its explosion effect, its blast wave, its
     * removal - without BossExplosionEvent. Nonzero: done; zero: not such a load. Game thread. (since API 1.51) */
    int32_t(ENGINE_PROTOCOL_CALL* ExplodeBossLoad)(void* object);
    /* The arm of a boss object (its BossArm part) turns to face direction (x, y, z; flat, as BossArmTurnEvent gives it)
     * at once, through its own turn, without BossArmTurnEvent. Nonzero: done; zero: not a boss object or no arm.
     * Game thread. (since API 1.52) */
    int32_t(ENGINE_PROTOCOL_CALL* TurnBossArm)(void* object, const float* direction);
    /* Boss02's progress (BossProgressEvent's): its state and the loads exploded in its arm. Nonzero: read; zero: not
     * a Boss02 or no arm. Game thread. (since API 1.53) */
    int32_t(ENGINE_PROTOCOL_CALL* GetBossProgress)(void* object, int32_t* state, int32_t* explodedLoads);
    /* Puts Boss02's progress to these values, as another game's boss has it; nothing else of its logic runs (what a
     * state brings is that game's). Nonzero: done; zero: not a Boss02 or no arm. Game thread. (since API 1.53) */
    int32_t(ENGINE_PROTOCOL_CALL* SetBossProgress)(void* object, int32_t state, int32_t explodedLoads);
    /* The game's death of the object (Obj::SetDead): its dead flag, and the first time the interface's notice and game
     * event 9 (GE_OBJECT_DIE) with its id - a vehicle's death effects not, those are Vehicle::Die's before it. For an
     * object whose death another game decided. Nonzero: dead (already too); zero: no such object. Game thread. (since
     * API 1.54) */
    int32_t(ENGINE_PROTOCOL_CALL* SetObjectDead)(int32_t objectId);
    /* The boss's arm holds the load loadId (-1: none) and, holding one, puts it at its hand as its animation's frame has
     * it (BossArm's own hold, which its update runs every update while it holds one: the load's position and rotation,
     * the hand's velocity over step kept for a throw). For a game whose boss logic does not run. Nonzero: done; zero:
     * no arm, or the load is gone (the arm then holds none). Game thread. (since API 1.55) */
    int32_t(ENGINE_PROTOCOL_CALL* HoldBossLoad)(void* object, int32_t loadId, float step);
    /* The game's handler of two touching vehicles runs for this contact, as for one of the physics' collision pass: the
     * ram's damage of both (their armor, a ram of a vehicle that rams as the player's multiplied), its sparks. Each
     * vehicle's body has the contact's linear velocity and no angular velocity while it runs (the point is the caller's,
     * not where the body is), then its own again; the physics makes no contact joint of
     * it. For a contact another game's physics met. Nonzero: run; zero: no such vehicles or parts, or a vehicle without
     * its physics body. Game thread. (since API 1.56) */
    int32_t(ENGINE_PROTOCOL_CALL* RunVehicleContact)(const EngineProtocolVehicleContact* contact);
    /* Each of vehicle's cabin gadgets' change of the object partObjectId put on (on nonzero) or taken off (zero), as
     * the vehicle's SetPart does for a part entering or leaving one of its slots: a part's own fields (a gun's fire
     * rate) carry its vehicle's gadgets, and so does its save. Taken off, the part is as it would be on no vehicle;
     * put on again, as it was. Nonzero: done; zero: not a vehicle, or no such object. Game thread. (since API 1.57) */
    int32_t(ENGINE_PROTOCOL_CALL* ApplyVehicleGadgetsToPart)(void* vehicle, int32_t partObjectId, int32_t on);
    /* LoadObjectXml as a save's load makes the object: in the objects manager's save mode, so it holds what the text
     * holds and nothing more - a part keeps the gadgets' changes its own fields carry (outside a save's load the game
     * puts the vehicle's gadgets on each part again), a slot the text leaves empty stays empty, a trunk item its saved
     * place does not take is left out (logged). For an object the game wrote (SaveObjectXml) to be made again as it
     * was. Game thread, in a level. (since API 1.57) */
    int32_t(ENGINE_PROTOCOL_CALL* LoadSavedObjectXml)(const char* text, int32_t length, const char* name);
} EngineProtocolApi;

/* ---- what an extension exports ----------------------------------------------------------- */

typedef struct EngineProtocolExtensionInfo
{
    uint32_t size;  /* sizeof(EngineProtocolExtensionInfo) */
    uint16_t apiVersionMajor;
    uint16_t apiVersionMinor;
    const char* name;     /* also its folder name: letters, digits, '-', '_' */
    const char* version;
} EngineProtocolExtensionInfo;

typedef const EngineProtocolExtensionInfo*(ENGINE_PROTOCOL_CALL* EngineProtocolExtensionGetInfoFunction)(void);
typedef int32_t(ENGINE_PROTOCOL_CALL* EngineProtocolExtensionStartFunction)(const EngineProtocolApi* api,
                                                                           EngineProtocolExtension* self);
typedef void(ENGINE_PROTOCOL_CALL* EngineProtocolExtensionStopFunction)(void);

#define ENGINE_PROTOCOL_EXTENSION_GET_INFO_EXPORT "EngineProtocolExtensionGetInfo"
#define ENGINE_PROTOCOL_EXTENSION_START_EXPORT "EngineProtocolExtensionStart"
#define ENGINE_PROTOCOL_EXTENSION_STOP_EXPORT "EngineProtocolExtensionStop"

/* ---- what engine-protocol.dll exports for the loader (input_di8.dll) ----------------------- */

/* Once, on the game's main thread while it loads its input plugin. Zero when it cannot run in
 * this game build (see the log in data\engine-protocol\logs). engine-protocol.dll stops by
 * itself as the game ends, before the game frees its input plugin. */
typedef int32_t(ENGINE_PROTOCOL_CALL* EngineProtocolInitializeFunction)(void);

#define ENGINE_PROTOCOL_INITIALIZE_EXPORT "EngineProtocolInitialize"

#ifdef __cplusplus
}
#endif

#endif
