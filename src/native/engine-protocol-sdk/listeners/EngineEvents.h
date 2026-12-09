// EngineEvents.h
//
// The engine events as C++ names, and which event type each one is. The structs are the C ones
// of EngineProtocolApi.h, so a listener gets exactly what the engine hook filled in.
//
//     Application       FrameEvent
//     Server            LevelLoadedEvent
//     ObjectContainer   ObjectCreatingEvent (can block), ObjectCreatedEvent, VehicleSpawnedEvent,
//                       ObjectRemovedEvent, VehicleRemovedEvent, LevelTickEvent, GameTimeChangedEvent,
//                       PassToMapEvent (can block), ObjectParentChangedEvent
//     BreakableObject   BreakableObjectStateEvent (can block)
//     PhysicObject      PhysicsObjectMovedEvent (EnginePhysicObject::WatchMoves), ScriptObjectPlacedEvent,
//                       CollisionDamageEvent
//     Radio             RadioFirstSeeEvent (can block)
//     Radar             RadarChangedEvent
//     Vehicle           VehicleDestinationEvent (can block), VehicleHeadlightsEvent (can block),
//                       VehicleGetUnstuckAskedEvent (can block),
//                       VehicleHornEvent (can block), VehicleAimStartedEvent, VehicleAimStoppedEvent,
//                       PlayerVehicleDestroyedEvent (can block), VehicleDamageEvent (can block),
//                       VehicleDamagedEvent, VehicleHealthLostEvent, VehicleWheelBrokenEvent (can block),
//                       VehicleDropChestEvent (can block), VehicleCustomControlEvent (can block),
//                       VehicleAppearanceEvent, VehicleAiFireEvent (can block), VehicleGhostRemovedEvent,
//                       VehicleModifierDroppedEvent
//     VehiclePartLoss   VehiclePartLostEvent (can block, stage Before)
//     VehiclePartDamage VehiclePartHealthChangedEvent
//     Repository        RepositoryOverflowEvent, ObjectRepositoryChangedEvent, RepositoryItemsChangeEvent (can
//                       block, stage Before)
//     Inventory         PlayerTakeChestsEvent (can block), InventoryWindowEvent, ItemDraggedEvent
//     Town              TownGateEvent (can block), TownEnteringEvent (can block), TownEnteredEvent,
//                       TownLeavingEvent, TownLeaveAskedEvent (can block), TownArticleChangedEvent
//     WorkshopService   WorkshopServiceEvent, WorkshopTradeEvent, TradeWindowEvent
//     WeatherManager    WeatherAppliedEvent
//     Quests            QuestStateChangedEvent, QuestChangeEvent (can block), QuestScriptEvent (can block, stage Before)
//     Story             QuestItemChangeEvent (can block), NpcSpokenCountChangedEvent, TriggerVariableChangedEvent,
//                       MapKnowledgeAddedEvent, JournalEntryEvent (can block)
//     Relationship      ToleranceChangeEvent (can block, stage Before)
//     NpcTalk           NpcTalkStartEvent (can block, stage Before), NpcTalkEndEvent,
//                       DialogReplyEvent (can block, stage Before), DialogPickEvent (can block, stage Before),
//                       DialogMessageChangedEvent, DialogReplyHoverEvent (can block),
//                       DialogReplyKeyEvent (can block)
//     PlayerMoney       PlayerMoneyChangeEvent (can block, stage Before), MoneyWindowRefreshedEvent
//     ScriptMessageBoxes MessageBoxEvent (can block, stage Before: the script gets result)
//     DynamicQuests     DynamicQuestStatusEvent (can block, stage Before), DynamicQuestCreateEvent (can block,
//                       stage Before), DynamicQuestFinishEvent (can block, stage Before)
//     Gun               GunTargetEvent, GunReloadEvent, GunFiringStartedEvent, GunFireOrderEvent
//     Boss              BossUpdateEvent (can block), BossDamageEvent (can block), BossActionEvent, BossExplosionEvent,
//                       BossArmTurnEvent, BossProgressEvent, BossArmHoldEvent
//     Team              TeamDecisionStepEvent (can block)
//     Trigger           TriggerScriptEvent (can block), TriggerScriptFinishedEvent, TriggerActivationEvent (can block)
//     WanderersManager  WandererSpawnEvent (can block)
//     Settlement        SettlementVehicleSpawnEvent (can block)
//     Renderer          RenderPresentEvent, RenderResetEvent
//     ApplicationFocus  ApplicationFocusEvent, GamePauseEvent
//     NavPoints         UserNavPointEvent
//     MapVisibility     MapCellOpenedEvent
//     MapInfo           TownPricesRecordedEvent
//     Barricades        BarricadeRollEvent (can block)
//     StaticAutoGuns    StaticAutoGunDamageEvent (can block), StaticAutoGunDestroyedEvent
//     Shots             GunShotEvent, GunShotResolvedEvent
//     InfectionZone     InfectionZoneUpdateEvent (can block)
//     UserInterface     WindowCreatedEvent, WindowCommandEvent (can block), WindowShownEvent,
//                       WindowHiddenEvent, WindowToFrontEvent, MotherPanelPageEvent, HudCounterEvent,
//                       HelpShowEvent (can block), ItemInfoFilledEvent, ItemSlotHighlightEvent
//     SavedGames        GameSavingEvent, GameSavedEvent, GameLoadingEvent, SaveGameRequestEvent (can
//                       block), LoadGameRequestEvent (can block)
//     Input             MouseInputEvent (can block)
//     GameImpulse       KeyboardInputEvent (can block)
//     Cinematic         CinematicEvent (Started, SkipAsked - can block: the cinematic goes on -,
//                       Skipped, Ended), ScriptCinematicEvent (can block)

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>

using FrameEvent = EngineProtocolFrameEvent;
using LevelLoadedEvent = EngineProtocolLevelLoadedEvent;
using LevelTickEvent = EngineProtocolLevelTickEvent;
using ObjectCreatingEvent = EngineProtocolObjectCreatingEvent;
using ObjectCreatedEvent = EngineProtocolObjectCreatedEvent;
using VehicleSpawnedEvent = EngineProtocolVehicleSpawnedEvent;
using VehicleRemovedEvent = EngineProtocolVehicleRemovedEvent;
using VehicleDestinationEvent = EngineProtocolVehicleDestinationEvent;
using GunTargetEvent = EngineProtocolGunTargetEvent;
using GunReloadEvent = EngineProtocolGunReloadEvent;
using TeamDecisionStepEvent = EngineProtocolTeamDecisionStepEvent;
using TriggerScriptEvent = EngineProtocolTriggerScriptEvent;
using TriggerScriptFinishedEvent = EngineProtocolTriggerScriptFinishedEvent;
using TriggerActivationEvent = EngineProtocolTriggerActivationEvent;
using ScriptCinematicEvent = EngineProtocolScriptCinematicEvent;
using WandererSpawnEvent = EngineProtocolWandererSpawnEvent;
using SettlementVehicleSpawnEvent = EngineProtocolSettlementVehicleSpawnEvent;
using RenderPresentEvent = EngineProtocolRenderPresentEvent;
using RenderResetEvent = EngineProtocolRenderResetEvent;
using WindowCreatedEvent = EngineProtocolWindowCreatedEvent;
using WindowShownEvent = EngineProtocolWindowShownEvent;
using WindowToFrontEvent = EngineProtocolWindowToFrontEvent;
using WindowHiddenEvent = EngineProtocolWindowHiddenEvent;
using TownLeaveAskedEvent = EngineProtocolTownLeaveAskedEvent;
using VehicleGhostRemovedEvent = EngineProtocolVehicleGhostRemovedEvent;
using WindowCommandEvent = EngineProtocolWindowCommandEvent;
using GameSavingEvent = EngineProtocolGameSavingEvent;
using GameSavedEvent = EngineProtocolGameSavedEvent;
using GameLoadingEvent = EngineProtocolGameLoadingEvent;
using SaveGameRequestEvent = EngineProtocolSaveGameRequestEvent;
using LoadGameRequestEvent = EngineProtocolLoadGameRequestEvent;
using GunFiringStartedEvent = EngineProtocolGunFiringStartedEvent;
using GunFireOrderEvent = EngineProtocolGunFireOrderEvent;
using ApplicationFocusEvent = EngineProtocolApplicationFocusEvent;
using InfectionZoneUpdateEvent = EngineProtocolInfectionZoneUpdateEvent;
using GamePauseEvent = EngineProtocolGamePauseEvent;
using UserNavPointEvent = EngineProtocolUserNavPointEvent;
using MotherPanelPageEvent = EngineProtocolMotherPanelPageEvent;
using StaticAutoGunDamageEvent = EngineProtocolStaticAutoGunDamageEvent;
using StaticAutoGunDestroyedEvent = EngineProtocolStaticAutoGunDestroyedEvent;
using GunShotEvent = EngineProtocolGunShotEvent;
using GunShotResolvedEvent = EngineProtocolGunShotResolvedEvent;
using MapCellOpenedEvent = EngineProtocolMapCellOpenedEvent;
using BarricadeRollEvent = EngineProtocolBarricadeRollEvent;
using VehicleAiFireEvent = EngineProtocolVehicleAiFireEvent;
using VehicleHeadlightsEvent = EngineProtocolVehicleHeadlightsEvent;
using VehicleGetUnstuckAskedEvent = EngineProtocolVehicleGetUnstuckAskedEvent;
using TownPricesRecordedEvent = EngineProtocolTownPricesRecordedEvent;
using HudCounterEvent = EngineProtocolHudCounterEvent;
using HelpShowEvent = EngineProtocolHelpShowEvent;
using ItemInfoFilledEvent = EngineProtocolItemInfoFilledEvent;
using ItemSlotHighlightEvent = EngineProtocolItemSlotHighlightEvent;
using VehicleHornEvent = EngineProtocolVehicleHornEvent;
// the same struct for both: distinct types, so a listener method tells which one it gets
struct VehicleAimStartedEvent : EngineProtocolVehicleAimEvent
{
};
struct VehicleAimStoppedEvent : EngineProtocolVehicleAimEvent
{
};
using PlayerVehicleDestroyedEvent = EngineProtocolPlayerVehicleDestroyedEvent;
using BreakableObjectStateEvent = EngineProtocolBreakableObjectStateEvent;
using ObjectRemovedEvent = EngineProtocolObjectRemovedEvent;
using MouseInputEvent = EngineProtocolMouseInputEvent;
using RadarChangedEvent = EngineProtocolRadarChangedEvent;
using RadioFirstSeeEvent = EngineProtocolRadioFirstSeeEvent;
using PassToMapEvent = EngineProtocolPassToMapEvent;
using VehicleDamageEvent = EngineProtocolVehicleDamageEvent;
using VehicleDamagedEvent = EngineProtocolVehicleDamagedEvent;
using VehicleHealthLostEvent = EngineProtocolVehicleHealthLostEvent;
using VehicleModifierDroppedEvent = EngineProtocolVehicleModifierDroppedEvent;
using BossUpdateEvent = EngineProtocolBossUpdateEvent;
using BossDamageEvent = EngineProtocolBossDamageEvent;
using BossActionEvent = EngineProtocolBossActionEvent;
using BossExplosionEvent = EngineProtocolBossExplosionEvent;
using BossArmTurnEvent = EngineProtocolBossArmTurnEvent;
using BossProgressEvent = EngineProtocolBossProgressEvent;
using BossArmHoldEvent = EngineProtocolBossArmHoldEvent;
using VehicleWheelBrokenEvent = EngineProtocolVehicleWheelBrokenEvent;
using KeyboardInputEvent = EngineProtocolKeyboardInputEvent;
using VehicleDropChestEvent = EngineProtocolVehicleDropChestEvent;
using RepositoryOverflowEvent = EngineProtocolRepositoryOverflowEvent;
using PlayerTakeChestsEvent = EngineProtocolPlayerTakeChestsEvent;
using InventoryWindowEvent = EngineProtocolInventoryWindowEvent;
using TownGateEvent = EngineProtocolTownGateEvent;
using TownEnteringEvent = EngineProtocolTownEnteringEvent;
using TownEnteredEvent = EngineProtocolTownEnteredEvent;
using TownLeavingEvent = EngineProtocolTownLeavingEvent;
using VehicleCustomControlEvent = EngineProtocolVehicleCustomControlEvent;
using VehicleAppearanceEvent = EngineProtocolVehicleAppearanceEvent;
using WorkshopServiceEvent = EngineProtocolWorkshopServiceEvent;
using WorkshopTradeEvent = EngineProtocolWorkshopTradeEvent;
using TradeWindowEvent = EngineProtocolTradeWindowEvent;
using ItemDraggedEvent = EngineProtocolItemDraggedEvent;
using WeatherAppliedEvent = EngineProtocolWeatherAppliedEvent;
using GameTimeChangedEvent = EngineProtocolGameTimeChangedEvent;
using PhysicsObjectMovedEvent = EngineProtocolPhysicsObjectMovedEvent;
using CollisionDamageEvent = EngineProtocolCollisionDamageEvent;
using ScriptObjectPlacedEvent = EngineProtocolScriptObjectPlacedEvent;
using VehiclePartLostEvent = EngineProtocolVehiclePartLostEvent;
using VehiclePartHealthChangedEvent = EngineProtocolVehiclePartHealthChangedEvent;
using ObjectRepositoryChangedEvent = EngineProtocolObjectRepositoryChangedEvent;
using ObjectParentChangedEvent = EngineProtocolObjectParentChangedEvent;
using TownArticleChangedEvent = EngineProtocolTownArticleChangedEvent;
using RepositoryItemsChangeEvent = EngineProtocolRepositoryItemsChangeEvent;
using QuestStateChangedEvent = EngineProtocolQuestStateChangedEvent;
using QuestChangeEvent = EngineProtocolQuestChangeEvent;
using QuestScriptEvent = EngineProtocolQuestScriptEvent;
using QuestItemChangeEvent = EngineProtocolQuestItemChangeEvent;
using NpcSpokenCountChangedEvent = EngineProtocolNpcSpokenCountChangedEvent;
using TriggerVariableChangedEvent = EngineProtocolTriggerVariableChangedEvent;
using MapKnowledgeAddedEvent = EngineProtocolMapKnowledgeAddedEvent;
using JournalEntryEvent = EngineProtocolJournalEntryEvent;
using ToleranceChangeEvent = EngineProtocolToleranceChangeEvent;
using NpcTalkStartEvent = EngineProtocolNpcTalkStartEvent;
using NpcTalkEndEvent = EngineProtocolNpcTalkEndEvent;
using DialogReplyEvent = EngineProtocolDialogReplyEvent;
using DialogPickEvent = EngineProtocolDialogPickEvent;
using DialogMessageChangedEvent = EngineProtocolDialogMessageChangedEvent;
using DialogReplyHoverEvent = EngineProtocolDialogReplyHoverEvent;
using DialogReplyKeyEvent = EngineProtocolDialogReplyKeyEvent;
using MoneyWindowRefreshedEvent = EngineProtocolMoneyWindowRefreshedEvent;
using PlayerMoneyChangeEvent = EngineProtocolPlayerMoneyChangeEvent;
using MessageBoxEvent = EngineProtocolMessageBoxEvent;
using CinematicEvent = EngineProtocolCinematicEvent;
using DynamicQuestStatusEvent = EngineProtocolDynamicQuestStatusEvent;
using DynamicQuestCreateEvent = EngineProtocolDynamicQuestCreateEvent;
using DynamicQuestFinishEvent = EngineProtocolDynamicQuestFinishEvent;

enum class EventResult : std::int32_t
{
    Continue = EngineProtocolEventResult_Continue,
    Block = EngineProtocolEventResult_Block,  // only events marked "can block" above
};

template <typename Event>
struct EngineEventType;  // no type: not an engine event

#define ENGINE_PROTOCOL_EVENT_TYPE(EventStruct, typeValue)                                              \
    template <>                                                                                       \
    struct EngineEventType<EventStruct>                                                               \
    {                                                                                                 \
        static constexpr EngineProtocolEventType Value = typeValue;                                   \
    };

ENGINE_PROTOCOL_EVENT_TYPE(FrameEvent, EngineProtocolEvent_Frame)
ENGINE_PROTOCOL_EVENT_TYPE(LevelLoadedEvent, EngineProtocolEvent_LevelLoaded)
ENGINE_PROTOCOL_EVENT_TYPE(LevelTickEvent, EngineProtocolEvent_LevelTick)
ENGINE_PROTOCOL_EVENT_TYPE(ObjectCreatingEvent, EngineProtocolEvent_ObjectCreating)
ENGINE_PROTOCOL_EVENT_TYPE(ObjectCreatedEvent, EngineProtocolEvent_ObjectCreated)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleSpawnedEvent, EngineProtocolEvent_VehicleSpawned)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleRemovedEvent, EngineProtocolEvent_VehicleRemoved)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleDestinationEvent, EngineProtocolEvent_VehicleDestination)
ENGINE_PROTOCOL_EVENT_TYPE(GunTargetEvent, EngineProtocolEvent_GunTarget)
ENGINE_PROTOCOL_EVENT_TYPE(TeamDecisionStepEvent, EngineProtocolEvent_TeamDecisionStep)
ENGINE_PROTOCOL_EVENT_TYPE(TriggerScriptEvent, EngineProtocolEvent_TriggerScript)
ENGINE_PROTOCOL_EVENT_TYPE(TriggerScriptFinishedEvent, EngineProtocolEvent_TriggerScriptFinished)
ENGINE_PROTOCOL_EVENT_TYPE(WandererSpawnEvent, EngineProtocolEvent_WandererSpawn)
ENGINE_PROTOCOL_EVENT_TYPE(SettlementVehicleSpawnEvent, EngineProtocolEvent_SettlementVehicleSpawn)
ENGINE_PROTOCOL_EVENT_TYPE(RenderPresentEvent, EngineProtocolEvent_RenderPresent)
ENGINE_PROTOCOL_EVENT_TYPE(RenderResetEvent, EngineProtocolEvent_RenderReset)
ENGINE_PROTOCOL_EVENT_TYPE(WindowCreatedEvent, EngineProtocolEvent_WindowCreated)
ENGINE_PROTOCOL_EVENT_TYPE(WindowCommandEvent, EngineProtocolEvent_WindowCommand)
ENGINE_PROTOCOL_EVENT_TYPE(GameSavingEvent, EngineProtocolEvent_GameSaving)
ENGINE_PROTOCOL_EVENT_TYPE(GameSavedEvent, EngineProtocolEvent_GameSaved)
ENGINE_PROTOCOL_EVENT_TYPE(GameLoadingEvent, EngineProtocolEvent_GameLoading)
ENGINE_PROTOCOL_EVENT_TYPE(SaveGameRequestEvent, EngineProtocolEvent_SaveGameRequest)
ENGINE_PROTOCOL_EVENT_TYPE(LoadGameRequestEvent, EngineProtocolEvent_LoadGameRequest)
ENGINE_PROTOCOL_EVENT_TYPE(GunFiringStartedEvent, EngineProtocolEvent_GunFiringStarted)
ENGINE_PROTOCOL_EVENT_TYPE(GunFireOrderEvent, EngineProtocolEvent_GunFireOrder)
ENGINE_PROTOCOL_EVENT_TYPE(ApplicationFocusEvent, EngineProtocolEvent_ApplicationFocus)
ENGINE_PROTOCOL_EVENT_TYPE(InfectionZoneUpdateEvent, EngineProtocolEvent_InfectionZoneUpdate)
ENGINE_PROTOCOL_EVENT_TYPE(GamePauseEvent, EngineProtocolEvent_GamePause)
ENGINE_PROTOCOL_EVENT_TYPE(UserNavPointEvent, EngineProtocolEvent_UserNavPoint)
ENGINE_PROTOCOL_EVENT_TYPE(MotherPanelPageEvent, EngineProtocolEvent_MotherPanelPage)
ENGINE_PROTOCOL_EVENT_TYPE(StaticAutoGunDamageEvent, EngineProtocolEvent_StaticAutoGunDamage)
ENGINE_PROTOCOL_EVENT_TYPE(StaticAutoGunDestroyedEvent, EngineProtocolEvent_StaticAutoGunDestroyed)
ENGINE_PROTOCOL_EVENT_TYPE(GunShotEvent, EngineProtocolEvent_GunShot)
ENGINE_PROTOCOL_EVENT_TYPE(GunShotResolvedEvent, EngineProtocolEvent_GunShotResolved)
ENGINE_PROTOCOL_EVENT_TYPE(MapCellOpenedEvent, EngineProtocolEvent_MapCellOpened)
ENGINE_PROTOCOL_EVENT_TYPE(BarricadeRollEvent, EngineProtocolEvent_BarricadeRoll)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleAiFireEvent, EngineProtocolEvent_VehicleAiFire)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleHeadlightsEvent, EngineProtocolEvent_VehicleHeadlights)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleGetUnstuckAskedEvent, EngineProtocolEvent_VehicleGetUnstuckAsked)
ENGINE_PROTOCOL_EVENT_TYPE(TownPricesRecordedEvent, EngineProtocolEvent_TownPricesRecorded)
ENGINE_PROTOCOL_EVENT_TYPE(HudCounterEvent, EngineProtocolEvent_HudCounter)
ENGINE_PROTOCOL_EVENT_TYPE(HelpShowEvent, EngineProtocolEvent_HelpShow)
ENGINE_PROTOCOL_EVENT_TYPE(ItemInfoFilledEvent, EngineProtocolEvent_ItemInfoFilled)
ENGINE_PROTOCOL_EVENT_TYPE(ItemSlotHighlightEvent, EngineProtocolEvent_ItemSlotHighlight)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleHornEvent, EngineProtocolEvent_VehicleHorn)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleAimStartedEvent, EngineProtocolEvent_VehicleAimStarted)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleAimStoppedEvent, EngineProtocolEvent_VehicleAimStopped)
ENGINE_PROTOCOL_EVENT_TYPE(PlayerVehicleDestroyedEvent, EngineProtocolEvent_PlayerVehicleDestroyed)
ENGINE_PROTOCOL_EVENT_TYPE(BreakableObjectStateEvent, EngineProtocolEvent_BreakableObjectState)
ENGINE_PROTOCOL_EVENT_TYPE(ObjectRemovedEvent, EngineProtocolEvent_ObjectRemoved)
ENGINE_PROTOCOL_EVENT_TYPE(MouseInputEvent, EngineProtocolEvent_MouseInput)
ENGINE_PROTOCOL_EVENT_TYPE(RadarChangedEvent, EngineProtocolEvent_RadarChanged)
ENGINE_PROTOCOL_EVENT_TYPE(RadioFirstSeeEvent, EngineProtocolEvent_RadioFirstSee)
ENGINE_PROTOCOL_EVENT_TYPE(PassToMapEvent, EngineProtocolEvent_PassToMap)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleDamageEvent, EngineProtocolEvent_VehicleDamage)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleDamagedEvent, EngineProtocolEvent_VehicleDamaged)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleHealthLostEvent, EngineProtocolEvent_VehicleHealthLost)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleModifierDroppedEvent, EngineProtocolEvent_VehicleModifierDropped)
ENGINE_PROTOCOL_EVENT_TYPE(BossUpdateEvent, EngineProtocolEvent_BossUpdate)
ENGINE_PROTOCOL_EVENT_TYPE(BossDamageEvent, EngineProtocolEvent_BossDamage)
ENGINE_PROTOCOL_EVENT_TYPE(BossActionEvent, EngineProtocolEvent_BossAction)
ENGINE_PROTOCOL_EVENT_TYPE(BossExplosionEvent, EngineProtocolEvent_BossExplosion)
ENGINE_PROTOCOL_EVENT_TYPE(BossArmTurnEvent, EngineProtocolEvent_BossArmTurn)
ENGINE_PROTOCOL_EVENT_TYPE(BossProgressEvent, EngineProtocolEvent_BossProgress)
ENGINE_PROTOCOL_EVENT_TYPE(BossArmHoldEvent, EngineProtocolEvent_BossArmHold)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleWheelBrokenEvent, EngineProtocolEvent_VehicleWheelBroken)
ENGINE_PROTOCOL_EVENT_TYPE(KeyboardInputEvent, EngineProtocolEvent_KeyboardInput)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleDropChestEvent, EngineProtocolEvent_VehicleDropChest)
ENGINE_PROTOCOL_EVENT_TYPE(RepositoryOverflowEvent, EngineProtocolEvent_RepositoryOverflow)
ENGINE_PROTOCOL_EVENT_TYPE(PlayerTakeChestsEvent, EngineProtocolEvent_PlayerTakeChests)
ENGINE_PROTOCOL_EVENT_TYPE(InventoryWindowEvent, EngineProtocolEvent_InventoryWindow)
ENGINE_PROTOCOL_EVENT_TYPE(TownGateEvent, EngineProtocolEvent_TownGate)
ENGINE_PROTOCOL_EVENT_TYPE(TownEnteringEvent, EngineProtocolEvent_TownEntering)
ENGINE_PROTOCOL_EVENT_TYPE(TownEnteredEvent, EngineProtocolEvent_TownEntered)
ENGINE_PROTOCOL_EVENT_TYPE(TownLeavingEvent, EngineProtocolEvent_TownLeaving)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleCustomControlEvent, EngineProtocolEvent_VehicleCustomControl)
ENGINE_PROTOCOL_EVENT_TYPE(WorkshopServiceEvent, EngineProtocolEvent_WorkshopService)
ENGINE_PROTOCOL_EVENT_TYPE(WorkshopTradeEvent, EngineProtocolEvent_WorkshopTrade)
ENGINE_PROTOCOL_EVENT_TYPE(TradeWindowEvent, EngineProtocolEvent_TradeWindow)
ENGINE_PROTOCOL_EVENT_TYPE(WindowShownEvent, EngineProtocolEvent_WindowShown)
ENGINE_PROTOCOL_EVENT_TYPE(WindowToFrontEvent, EngineProtocolEvent_WindowToFront)
ENGINE_PROTOCOL_EVENT_TYPE(WindowHiddenEvent, EngineProtocolEvent_WindowHidden)
ENGINE_PROTOCOL_EVENT_TYPE(TownLeaveAskedEvent, EngineProtocolEvent_TownLeaveAsked)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleGhostRemovedEvent, EngineProtocolEvent_VehicleGhostRemoved)
ENGINE_PROTOCOL_EVENT_TYPE(ItemDraggedEvent, EngineProtocolEvent_ItemDragged)
ENGINE_PROTOCOL_EVENT_TYPE(VehicleAppearanceEvent, EngineProtocolEvent_VehicleAppearance)
ENGINE_PROTOCOL_EVENT_TYPE(WeatherAppliedEvent, EngineProtocolEvent_WeatherApplied)
ENGINE_PROTOCOL_EVENT_TYPE(GameTimeChangedEvent, EngineProtocolEvent_GameTimeChanged)
ENGINE_PROTOCOL_EVENT_TYPE(PhysicsObjectMovedEvent, EngineProtocolEvent_PhysicsObjectMoved)
ENGINE_PROTOCOL_EVENT_TYPE(CollisionDamageEvent, EngineProtocolEvent_CollisionDamage)
ENGINE_PROTOCOL_EVENT_TYPE(ScriptObjectPlacedEvent, EngineProtocolEvent_ScriptObjectPlaced)
ENGINE_PROTOCOL_EVENT_TYPE(VehiclePartLostEvent, EngineProtocolEvent_VehiclePartLost)
ENGINE_PROTOCOL_EVENT_TYPE(VehiclePartHealthChangedEvent, EngineProtocolEvent_VehiclePartHealthChanged)
ENGINE_PROTOCOL_EVENT_TYPE(ObjectRepositoryChangedEvent, EngineProtocolEvent_ObjectRepositoryChanged)
ENGINE_PROTOCOL_EVENT_TYPE(ObjectParentChangedEvent, EngineProtocolEvent_ObjectParentChanged)
ENGINE_PROTOCOL_EVENT_TYPE(TownArticleChangedEvent, EngineProtocolEvent_TownArticleChanged)
ENGINE_PROTOCOL_EVENT_TYPE(RepositoryItemsChangeEvent, EngineProtocolEvent_RepositoryItemsChange)
ENGINE_PROTOCOL_EVENT_TYPE(TriggerActivationEvent, EngineProtocolEvent_TriggerActivation)
ENGINE_PROTOCOL_EVENT_TYPE(ScriptCinematicEvent, EngineProtocolEvent_ScriptCinematic)
ENGINE_PROTOCOL_EVENT_TYPE(QuestStateChangedEvent, EngineProtocolEvent_QuestStateChanged)
ENGINE_PROTOCOL_EVENT_TYPE(QuestChangeEvent, EngineProtocolEvent_QuestChange)
ENGINE_PROTOCOL_EVENT_TYPE(QuestScriptEvent, EngineProtocolEvent_QuestScript)
ENGINE_PROTOCOL_EVENT_TYPE(QuestItemChangeEvent, EngineProtocolEvent_QuestItemChange)
ENGINE_PROTOCOL_EVENT_TYPE(NpcSpokenCountChangedEvent, EngineProtocolEvent_NpcSpokenCountChanged)
ENGINE_PROTOCOL_EVENT_TYPE(TriggerVariableChangedEvent, EngineProtocolEvent_TriggerVariableChanged)
ENGINE_PROTOCOL_EVENT_TYPE(MapKnowledgeAddedEvent, EngineProtocolEvent_MapKnowledgeAdded)
ENGINE_PROTOCOL_EVENT_TYPE(JournalEntryEvent, EngineProtocolEvent_JournalEntry)
ENGINE_PROTOCOL_EVENT_TYPE(GunReloadEvent, EngineProtocolEvent_GunReload)
ENGINE_PROTOCOL_EVENT_TYPE(ToleranceChangeEvent, EngineProtocolEvent_ToleranceChange)
ENGINE_PROTOCOL_EVENT_TYPE(NpcTalkStartEvent, EngineProtocolEvent_NpcTalkStart)
ENGINE_PROTOCOL_EVENT_TYPE(NpcTalkEndEvent, EngineProtocolEvent_NpcTalkEnd)
ENGINE_PROTOCOL_EVENT_TYPE(DialogReplyEvent, EngineProtocolEvent_DialogReply)
ENGINE_PROTOCOL_EVENT_TYPE(DialogPickEvent, EngineProtocolEvent_DialogPick)
ENGINE_PROTOCOL_EVENT_TYPE(DialogMessageChangedEvent, EngineProtocolEvent_DialogMessageChanged)
ENGINE_PROTOCOL_EVENT_TYPE(DialogReplyHoverEvent, EngineProtocolEvent_DialogReplyHover)
ENGINE_PROTOCOL_EVENT_TYPE(DialogReplyKeyEvent, EngineProtocolEvent_DialogReplyKey)
ENGINE_PROTOCOL_EVENT_TYPE(MoneyWindowRefreshedEvent, EngineProtocolEvent_MoneyWindowRefreshed)
ENGINE_PROTOCOL_EVENT_TYPE(PlayerMoneyChangeEvent, EngineProtocolEvent_PlayerMoneyChange)
ENGINE_PROTOCOL_EVENT_TYPE(MessageBoxEvent, EngineProtocolEvent_MessageBox)
ENGINE_PROTOCOL_EVENT_TYPE(CinematicEvent, EngineProtocolEvent_Cinematic)
ENGINE_PROTOCOL_EVENT_TYPE(DynamicQuestStatusEvent, EngineProtocolEvent_DynamicQuestStatus)
ENGINE_PROTOCOL_EVENT_TYPE(DynamicQuestCreateEvent, EngineProtocolEvent_DynamicQuestCreate)
ENGINE_PROTOCOL_EVENT_TYPE(DynamicQuestFinishEvent, EngineProtocolEvent_DynamicQuestFinish)

#undef ENGINE_PROTOCOL_EVENT_TYPE
