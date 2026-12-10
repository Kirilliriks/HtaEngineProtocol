// ApiTable.cpp

#include "extensions/ApiTable.h"

#include "EngineTypesLayout.h"

#include "engine/LocationHooks.h"
#include "engine/DialogChoices.h"
#include "engine/ApplicationHooks.h"
#include "engine/BossHooks.h"
#include "engine/BreakableObjectHooks.h"
#include "engine/CinematicHooks.h"
#include "engine/DrivingCamera.h"
#include "engine/DynamicQuestHooks.h"
#include "engine/EngineHooks.h"
#include "engine/GameFiles.h"
#include "engine/GameImpulseHooks.h"
#include "engine/CrashFiles.h"
#include "engine/OnScreenCells.h"
#include "engine/Headless.h"
#include "engine/InputPlugin.h"
#include "engine/GunHooks.h"
#include "engine/Inventory.h"
#include "engine/RepositoryHooks.h"
#include "engine/ObjContainerHooks.h"
#include "engine/OptionsWindow.h"
#include "engine/PhysicObjHooks.h"
#include "engine/PlayerVehicle.h"
#include "engine/HudColors.h"
#include "engine/ItemInfo.h"
#include "engine/CaravanTeamHooks.h"
#include "engine/MapInfo.h"
#include "engine/MapVisibility.h"
#include "engine/Shots.h"
#include "engine/NavPoints.h"
#include "engine/StaticAutoGunHooks.h"
#include "engine/NpcTalk.h"
#include "engine/TradeWindow.h"
#include "engine/ObjectXml.h"
#include "engine/Quests.h"
#include "engine/SavedGames.h"
#include "engine/ScriptThreads.h"
#include "engine/RelationshipHooks.h"
#include "engine/Renderer.h"
#include "engine/Story.h"
#include "engine/TargetInfo.h"
#include "engine/Texts.h"
#include "engine/TownHooks.h"
#include "engine/TownStorages.h"
#include "engine/WorkshopHooks.h"
#include "engine/WorkshopService.h"
#include "engine/UnavoidableCommunityPatchInjection.h"
#include "engine/UserInterface.h"
#include "engine/VehicleHooks.h"
#include "engine/VehiclePartDamage.h"
#include "engine/VehiclePartLoss.h"
#include "engine/WeatherManagerHooks.h"
#include "extensions/EventDispatcher.h"
#include "extensions/ExtensionLoader.h"
#include "extensions/SettingsRegistry.h"
#include "extensions/ToolRegistry.h"
#include "logging/Log.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Chest.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <optional>
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace
{
    constexpr auto EventTypeNames = std::to_array<const char*>({
        "Frame",          "LevelLoaded",      "LevelTick",          "ObjectCreating",        "ObjectCreated",
        "VehicleSpawned", "VehicleRemoved",   "VehicleDestination", "GunTarget",             "TeamDecisionStep",
        "TriggerScript",  "TriggerScriptFinished", "WandererSpawn", "RenderPresent",         "RenderReset",
        "WindowCreated",  "WindowCommand",    "GameSaving",         "GameSaved",             "GameLoading",
        "VehicleHeadlights", "VehicleHorn", "VehicleAimStarted", "VehicleAimStopped", "PlayerVehicleDestroyed",
        "BreakableObjectState", "ObjectRemoved", "MouseInput", "RadarChanged", "VehicleDamage",
        "KeyboardInput",  "VehicleDropChest", "RepositoryOverflow",
        "PlayerTakeChests", "InventoryWindow", "TownGate", "TownEntering",
        "TownEntered",    "TownLeaving",      "VehicleCustomControl", "WorkshopService",
        "WorkshopTrade",  "ItemDragged",      "VehicleAppearance",    "WeatherApplied",
        "GameTimeChanged", "PhysicsObjectMoved", "VehiclePartLost", "ObjectRepositoryChanged",
        "QuestStateChanged", "QuestChange",   "QuestScript",        "QuestItemChange",
        "NpcSpokenCountChanged", "TriggerVariableChanged", "MapKnowledgeAdded", "JournalEntry",
        "GunReload",      "ToleranceChange",  "NpcTalkStart",       "NpcTalkEnd",            "DialogReply",
        "VehiclePartHealthChanged", "DialogPick", "PlayerMoneyChange", "MessageBox", "DynamicQuestStatus",
        "DynamicQuestCreate", "DynamicQuestFinish", "Cinematic", "Reserved70", "TradeWindow", "WindowShown", "WindowHidden",
        "DialogMessageChanged", "DialogReplyHover", "MoneyWindowRefreshed", "DialogReplyKey", "TownLeaveAsked",
        "VehicleGhostRemoved", "RadioFirstSee", "PassToMap", "WindowToFront", "SaveGameRequest",
        "LoadGameRequest", "GunFiringStarted", "VehicleAiFire", "ScriptObjectPlaced", "GunFireOrder",
        "ApplicationFocus", "InfectionZoneUpdate", "GamePause", "UserNavPoint", "MotherPanelPage", "MapCellOpened", "BarricadeRoll",
        "StaticAutoGunDamage", "StaticAutoGunDestroyed", "GunShot", "VehicleDamaged", "VehicleWheelBroken", "GunShotResolved", "VehicleHealthLost",
        "SettlementVehicleSpawn", "VehicleGetUnstuckAsked", "TownPricesRecorded", "HudCounter", "HelpShow",
        "ItemInfoFilled", "ItemSlotHighlight", "RepositoryItemsChange", "TriggerActivation", "ScriptCinematic",
        "ObjectParentChanged", "TownArticleChanged", "VehicleModifierDropped", "BossUpdate", "BossDamage",
        "BossAction", "BossExplosion", "BossArmTurn", "BossProgress", "BossArmHold", "VehicleContact",
    });
    // a name for every event (a new event without one would be a null name in the log)
    static_assert(EventTypeNames.size() == EngineProtocolEvent_Count);

    // An extension's buffer gets a text one of two ways, the same for every function of its kind
    // (EngineProtocolApi.h):
    //  - a name (a short text): with its terminating zero, cut to capacity - 1 bytes; the text's whole length is
    //    returned, so a cut one shows (a length of capacity or more);
    //  - serialized data (XML): its bytes without a zero, written only when capacity holds them all; their length is
    //    returned (above capacity: nothing written, call again with as much room).
    std::int32_t CopyName(std::string_view text, char* buffer, std::int32_t capacity)
    {
        if (buffer != nullptr && capacity > 0)
        {
            const std::size_t length = std::min(text.size(), static_cast<std::size_t>(capacity) - 1);
            std::memcpy(buffer, text.data(), length);
            buffer[length] = '\0';
        }
        return static_cast<std::int32_t>(text.size());
    }

    std::int32_t CopyData(std::string_view data, char* buffer, std::int32_t capacity)
    {
        if (buffer != nullptr && capacity >= 0 && static_cast<std::size_t>(capacity) >= data.size())
        {
            std::memcpy(buffer, data.data(), data.size());
        }
        return static_cast<std::int32_t>(data.size());
    }

    std::string versionText;
    std::string gameDataName;
    std::int32_t vehicleSkinCount = 0;
    std::wstring gameDirectoryText;
    EngineProtocolLayouts layouts{};
    EngineProtocolLuaApi lua{};
    EngineProtocolApi api{};

    const char* ENGINE_PROTOCOL_CALL GetExtensionName(const EngineProtocolExtension* self)
    {
        return self != nullptr ? self->name.c_str() : "engine-protocol";
    }

    const wchar_t* ENGINE_PROTOCOL_CALL GetExtensionDataDirectory(const EngineProtocolExtension* self)
    {
        return self != nullptr ? self->dataDirectory.c_str() : L"";
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddListener(EngineProtocolExtension* self, EngineProtocolEventType eventType,
                                                  EngineProtocolListenerFunction function, void* context)
    {
        if (eventType < 0 || eventType >= EngineProtocolEvent_Count || function == nullptr)
        {
            Log::Write("{}: listener refused (event type {}, function {})", GetExtensionName(self),
                       static_cast<int>(eventType), function != nullptr ? "set" : "null");
            return 0;
        }
        if (std::string errorMessage; !Engine::InstallHooks(eventType, errorMessage))
        {
            Log::Write("{}: event {} is not available in this game build: {}", GetExtensionName(self),
                       EventTypeNames[eventType], errorMessage);
            return 0;
        }
        return EventDispatcher::Add(self, eventType, function, context);
    }

    void ENGINE_PROTOCOL_CALL RemoveListener(std::int32_t listenerId)
    {
        EventDispatcher::Remove(listenerId);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetListenerEnabled(std::int32_t listenerId, std::int32_t enabled)
    {
        return EventDispatcher::SetEnabled(listenerId, enabled != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ClaimTool(EngineProtocolExtension* self, const char* toolName)
    {
        return toolName != nullptr && ToolRegistry::Claim(self, toolName) ? 1 : 0;
    }

    void ENGINE_PROTOCOL_CALL ReleaseTool(EngineProtocolExtension* self, const char* toolName)
    {
        if (toolName != nullptr)
        {
            ToolRegistry::Release(self, toolName);
        }
    }

    void* ENGINE_PROTOCOL_CALL FindObject(std::int32_t objectId)
    {
        return reinterpret_cast<void*>(Engine::ObjContainerHooks::FindObject(objectId));
    }

    const void* ENGINE_PROTOCOL_CALL GetPrototypeClass(std::int32_t prototypeId)
    {
        return reinterpret_cast<const void*>(Engine::ObjContainerHooks::GetPrototypeClass(prototypeId));
    }

    const void* ENGINE_PROTOCOL_CALL GetPrototype(std::int32_t prototypeId)
    {
        return reinterpret_cast<const void*>(Engine::ObjContainerHooks::GetPrototype(prototypeId));
    }

    void* ENGINE_PROTOCOL_CALL GetUiWindow(std::int32_t windowId)
    {
        return reinterpret_cast<void*>(Engine::UserInterface::GetWindow(windowId));
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiWindowId(const char* windowName)
    {
        return Engine::UserInterface::GetWindowId(windowName);
    }

    void* ENGINE_PROTOCOL_CALL CreateUiWindow(const char* className, const char* layoutFile)
    {
        return reinterpret_cast<void*>(Engine::UserInterface::CreateWindowFromLayout(className, layoutFile));
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddUiWindow(void* window)
    {
        return Engine::UserInterface::AddWindow(reinterpret_cast<std::uintptr_t>(window));
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetUiWindowVisible(std::int32_t windowId, std::int32_t visible)
    {
        return Engine::UserInterface::SetWindowVisible(windowId, visible != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddUiChildWindow(void* parent, void* child)
    {
        return Engine::UserInterface::AddChildWindow(reinterpret_cast<std::uintptr_t>(parent),
                                                     reinterpret_cast<std::uintptr_t>(child))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddUiListBoxItem(void* listBox, const char* text)
    {
        return Engine::UserInterface::AddListBoxItem(reinterpret_cast<std::uintptr_t>(listBox), text);
    }

    void ENGINE_PROTOCOL_CALL ClearUiListBox(void* listBox)
    {
        Engine::UserInterface::ClearListBox(reinterpret_cast<std::uintptr_t>(listBox));
    }

    std::int32_t ENGINE_PROTOCOL_CALL MeasureUiText(void* window, const char* text, float wrapWidth, float* size)
    {
        return Engine::UserInterface::MeasureText(reinterpret_cast<std::uintptr_t>(window), text, wrapWidth, size) ? 1
                                                                                                                 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SelectUiComboBoxData(void* comboBox, std::int32_t data)
    {
        return Engine::UserInterface::SelectComboBoxData(reinterpret_cast<std::uintptr_t>(comboBox), data);
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoadLevel(const char* levelName)
    {
        return Engine::ApplicationHooks::RequestLevelLoad(levelName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RedirectGameFile(const char* name, const char* replacement)
    {
        if (name == nullptr)
        {
            return 0;
        }
        std::string errorMessage;
        if (!Engine::GameFiles::RedirectFile(name, replacement != nullptr ? replacement : "", errorMessage))
        {
            Log::Write("files: '{}' not redirected: {}", name, errorMessage);
            return 0;
        }
        return 1;
    }

    void ENGINE_PROTOCOL_CALL SetVehicleHeadlights(void* vehicle, std::int32_t on)
    {
        Engine::VehicleHooks::SetHeadlights(reinterpret_cast<std::uintptr_t>(vehicle), on != 0);
    }

    void ENGINE_PROTOCOL_CALL SetVehicleHorn(void* vehicle, std::int32_t on)
    {
        Engine::VehicleHooks::SetHorn(reinterpret_cast<std::uintptr_t>(vehicle), on != 0);
    }

    std::int64_t ENGINE_PROTOCOL_CALL GetGameTime()
    {
        return Engine::ObjContainerHooks::GetGameTime();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetGameTime(std::int64_t milliseconds)
    {
        if (!Engine::ObjContainerHooks::SetGameTime(milliseconds))
        {
            return 0;
        }
        Engine::WeatherManagerHooks::Update();  // the light of that time (the game's own SetGameTime does it too)
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetWeather()
    {
        return Engine::WeatherManagerHooks::GetWeather();
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetWeatherCount()
    {
        return Engine::WeatherManagerHooks::GetWeatherCount();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetWeather(std::int32_t weather)
    {
        return Engine::WeatherManagerHooks::SetWeather(weather) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDayTime()
    {
        return Engine::WeatherManagerHooks::GetDayTime();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetDayTime(std::int32_t dayTime)
    {
        return Engine::WeatherManagerHooks::SetDayTime(dayTime) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetRelationship(std::int32_t belong1, std::int32_t belong2)
    {
        return Engine::TownHooks::GetRelationship(belong1, belong2);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetGunFullShellsInPool(void* gun)
    {
        return Engine::GunHooks::GetFullShellsInPool(reinterpret_cast<std::uintptr_t>(gun));
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReloadGun(void* gun)
    {
        return Engine::GunHooks::ReloadGun(reinterpret_cast<std::uintptr_t>(gun)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetProfile(const char* name)
    {
        return Engine::ApplicationHooks::SetProfile(name) ? 1 : 0;
    }

    const char* ENGINE_PROTOCOL_CALL GetProfileName()
    {
        return Engine::ApplicationHooks::GetProfileName();
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetObjectShownName(std::int32_t objectId, char* buffer, std::int32_t size)
    {
        return CopyName(Engine::ObjContainerHooks::GetShownName(objectId), buffer, size);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetObjectFullName(const char* objectName, const char* fullName)
    {
        return Engine::ObjContainerHooks::SetFullName(objectName, fullName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL QuitToMainMenu()
    {
        return Engine::ApplicationHooks::QuitToMainMenu() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL QuitGame()
    {
        return Engine::ApplicationHooks::QuitGame() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SaveGame(const char* description, const char* saveName, std::int32_t quick)
    {
        return Engine::SavedGames::SaveAs(description, saveName, quick != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AutoSaveGame(const char* description)
    {
        return Engine::SavedGames::AutoSave(description) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SaveNewGame(const char* description)
    {
        return Engine::SavedGames::SaveNew(description) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL DeleteSavedGame(const char* saveName)
    {
        return Engine::SavedGames::Delete(saveName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowLoadWindow()
    {
        return Engine::ApplicationHooks::ShowLoadWindow() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetLevelHeld(std::int32_t held)
    {
        return Engine::ApplicationHooks::SetLevelHeld(held != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsInObjectModelBox(std::int32_t objectId, const float* point, float margin)
    {
        return point != nullptr && Engine::PhysicObjHooks::IsInModelBox(objectId, point, margin) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiComboBoxSelectedData(void* comboBox)
    {
        return Engine::UserInterface::GetComboBoxSelectedData(reinterpret_cast<std::uintptr_t>(comboBox));
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetObjectIds(std::int32_t* ids, std::int32_t capacity)
    {
        return Engine::ObjContainerHooks::GetObjectIds(ids, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetCameraVehicle(std::int32_t objectId)
    {
        return Engine::DrivingCamera::SetVehicle(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPauseAllowed(std::int32_t allowed)
    {
        return Engine::ApplicationHooks::SetPauseAllowed(allowed != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetBreakableObjectState(void* object, std::int32_t state)
    {
        return Engine::BreakableObjectHooks::SetState(reinterpret_cast<std::uintptr_t>(object), state) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownGateState(void* town, EngineProtocolTownGateState state)
    {
        return Engine::TownHooks::SetGateState(reinterpret_cast<std::uintptr_t>(town), state) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownLetsPlayerIn(void* town, std::int32_t letsIn)
    {
        return Engine::TownHooks::SetLetsPlayerIn(reinterpret_cast<std::uintptr_t>(town), letsIn != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownRuined(void* town, std::int32_t ruined)
    {
        return Engine::TownHooks::SetRuined(reinterpret_cast<std::uintptr_t>(town), ruined != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL CanTownLetVehicleIn(void* town, void* vehicle)
    {
        return Engine::TownHooks::CanLetVehicleIn(reinterpret_cast<std::uintptr_t>(town),
                                             reinterpret_cast<std::uintptr_t>(vehicle))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL TownWouldLetVehicleIn(void* town, void* vehicle)
    {
        return Engine::TownHooks::WouldLetVehicleIn(reinterpret_cast<std::uintptr_t>(town),
                                               reinterpret_cast<std::uintptr_t>(vehicle))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetPhysicsObjectPosition(std::int32_t objectId, float* position)
    {
        return position != nullptr && Engine::PhysicObjHooks::GetPosition(objectId, position) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetPhysicsObjectRotation(std::int32_t objectId, float* rotation)
    {
        return rotation != nullptr && Engine::PhysicObjHooks::GetRotation(objectId, rotation) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetMotherPanelPage()
    {
        return Engine::UserInterface::GetMotherPanelPage();
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowMotherPanelPage(std::int32_t page)
    {
        return Engine::UserInterface::ShowMotherPanelPage(page) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RefreshNearbyTownIcon(void* vehicle)
    {
        return Engine::TownHooks::RefreshNearbyTownIcon(reinterpret_cast<std::uintptr_t>(vehicle)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPlayerHandBrakeHeld(std::int32_t held)
    {
        return Engine::GameImpulseHooks::SetHandBrakeHeld(held != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL UpdateShownLevelMap()
    {
        return Engine::HudColors::UpdateShownMap() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetVehicleUnstuck(std::int32_t objectId)
    {
        return Engine::VehicleHooks::GetUnstuck(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleGodMode(std::int32_t objectId, std::int32_t on)
    {
        return Engine::VehicleHooks::SetGodMode(objectId, on != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetNpcTalkButtonEnabled(std::int32_t npcObjectId, std::int32_t enabled,
                                                              const char* note)
    {
        return Engine::NpcTalk::SetTalkButtonEnabled(npcObjectId, enabled != 0, note != nullptr ? note : "") ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetUserNavPoint(const char* levelName, const float* position)
    {
        return Engine::NavPoints::SetUserLocation(levelName, position) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddFadingMessageById(const char* textId, const std::int32_t* numbers,
                                                           std::int32_t count)
    {
        return Engine::UserInterface::AddFadingMessageById(textId, numbers, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetStaticAutoGunControlled(void* turret, std::int32_t controlled)
    {
        return Engine::StaticAutoGunHooks::SetControlled(reinterpret_cast<std::uintptr_t>(turret), controlled != 0) ? 1 : 0;
    }

    void* ENGINE_PROTOCOL_CALL GetStaticAutoGunGun(void* turret)
    {
        return reinterpret_cast<void*>(Engine::StaticAutoGunHooks::GetGun(reinterpret_cast<std::uintptr_t>(turret)));
    }

    std::int32_t ENGINE_PROTOCOL_CALL DamageStaticAutoGun(void* turret, float amount, std::int32_t damageSourceObjectId)
    {
        return Engine::StaticAutoGunHooks::Damage(reinterpret_cast<std::uintptr_t>(turret), amount, damageSourceObjectId) ? 1
                                                                                                                       : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL FireGunShot(std::int32_t gunObjectId, const float* muzzle, const float* direction,
                                                  const EngineProtocolShotRewindTarget* targets, std::int32_t count)
    {
        return Engine::Shots::Fire(gunObjectId, muzzle, direction, targets, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetGunTargetObject(std::int32_t gunObjectId, std::int32_t targetObjectId)
    {
        return Engine::Shots::SetTargetObject(gunObjectId, targetObjectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetGunMuzzle(std::int32_t gunObjectId, float* muzzle, float* direction)
    {
        return Engine::Shots::GetMuzzle(gunObjectId, muzzle, direction) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetGunMember(std::int32_t gunObjectId, std::int32_t index)
    {
        return Engine::Shots::GetMember(gunObjectId, index);
    }

    std::int32_t ENGINE_PROTOCOL_CALL OpenMapCell(const char* levelName, std::int32_t cell)
    {
        return Engine::MapVisibility::OpenCell(levelName, cell) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetMapCells(std::int32_t index, char* levelName, std::int32_t levelNameCapacity,
                                                  std::uint8_t* cells, std::int32_t cellCapacity)
    {
        std::string name;
        std::vector<std::uint8_t> read;
        if (!Engine::MapVisibility::ReadLevel(index, name, read))
        {
            return -1;
        }
        CopyName(name, levelName, levelNameCapacity);
        if (cells != nullptr && cellCapacity > 0)
        {
            std::memcpy(cells, read.data(), std::min(read.size(), static_cast<std::size_t>(cellCapacity)));
        }
        return static_cast<std::int32_t>(read.size());
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleHudColor(std::int32_t objectId, std::uint32_t argb)
    {
        return Engine::HudColors::SetVehicleColor(objectId, argb) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowUiModelCharacter(void* window, const char* modelName, std::int32_t skin,
                                                           std::int32_t cfg)
    {
        return Engine::UserInterface::ShowModelCharacter(reinterpret_cast<std::uintptr_t>(window), modelName, skin, cfg)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiModelSkin(void* window)
    {
        return Engine::UserInterface::GetModelSkin(reinterpret_cast<std::uintptr_t>(window));
    }

    std::int32_t ENGINE_PROTOCOL_CALL RenameProfile(const char* name)
    {
        return Engine::ApplicationHooks::RenameProfile(name);
    }

    void ENGINE_PROTOCOL_CALL SetUiButtonPressed(void* button, std::int32_t pressed)
    {
        Engine::UserInterface::SetButtonPressed(reinterpret_cast<std::uintptr_t>(button), pressed != 0);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiModelTextureSetCount(void* window)
    {
        return Engine::UserInterface::GetModelTextureSetCount(reinterpret_cast<std::uintptr_t>(window));
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiModelSkinCount(void* window)
    {
        return Engine::UserInterface::GetModelSkinCount(reinterpret_cast<std::uintptr_t>(window));
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddUiComboBoxItem(void* comboBox, const char* text)
    {
        return Engine::UserInterface::AddComboBoxItem(reinterpret_cast<std::uintptr_t>(comboBox), text);
    }

    std::int32_t ENGINE_PROTOCOL_CALL ClearUiComboBox(void* comboBox)
    {
        return Engine::UserInterface::ClearComboBox(reinterpret_cast<std::uintptr_t>(comboBox)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SelectUiComboBoxItem(void* comboBox, std::int32_t index)
    {
        return Engine::UserInterface::SelectComboBoxItem(reinterpret_cast<std::uintptr_t>(comboBox), index) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiComboBoxSelection(void* comboBox)
    {
        return Engine::UserInterface::GetComboBoxSelection(reinterpret_cast<std::uintptr_t>(comboBox));
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoadAnimatedModels(const char* const* modelNames, std::int32_t count)
    {
        return Engine::UserInterface::LoadAnimatedModels(modelNames, count);
    }

    std::int32_t ENGINE_PROTOCOL_CALL ResetTownCameraMode()
    {
        return Engine::ApplicationHooks::ResetTownCameraMode() ? 1 : 0;
    }

    void ENGINE_PROTOCOL_CALL SetUiWindowHideAnimationSkipped(void* window, std::int32_t skipped)
    {
        Engine::UserInterface::SetWindowHideAnimationSkipped(reinterpret_cast<std::uintptr_t>(window), skipped != 0);
    }

    void ENGINE_PROTOCOL_CALL SetUiWindowPane(void* window, const char* paneName)
    {
        Engine::UserInterface::SetWindowPane(reinterpret_cast<std::uintptr_t>(window), paneName);
    }

    void ENGINE_PROTOCOL_CALL SetNpcTalkButtonDisabledPane(const char* paneName)
    {
        Engine::NpcTalk::SetDisabledTalkButtonPane(paneName);
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsAnimatedModelLoaded(const char* modelName)
    {
        return Engine::UserInterface::IsModelLoaded(modelName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiModelSkinParts(void* window, std::int32_t* counts, std::int32_t capacity)
    {
        return Engine::UserInterface::GetModelSkinParts(reinterpret_cast<std::uintptr_t>(window), counts, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SelectUiListBoxItem(void* listBox, std::int32_t index)
    {
        return Engine::UserInterface::SelectListBoxItem(reinterpret_cast<std::uintptr_t>(listBox), index) ? 1 : 0;
    }

    void* ENGINE_PROTOCOL_CALL CreateUiModelWindow(void* pattern, const char* className)
    {
        return reinterpret_cast<void*>(
            Engine::UserInterface::CreateModelWindow(reinterpret_cast<std::uintptr_t>(pattern), className));
    }

    void* ENGINE_PROTOCOL_CALL CreateUiDigitalWindow(void* pattern, std::int32_t largeSymbols)
    {
        return reinterpret_cast<void*>(
            Engine::UserInterface::CreateDigitalWindow(reinterpret_cast<std::uintptr_t>(pattern), largeSymbols != 0));
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetUiDigitalWindowNumber(void* window, std::int32_t number, std::int32_t width)
    {
        return Engine::UserInterface::SetDigitalWindowNumber(reinterpret_cast<std::uintptr_t>(window), number, width) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetUiWindowBackImage(void* window, const char* file)
    {
        return Engine::UserInterface::SetWindowBackImage(reinterpret_cast<std::uintptr_t>(window), file) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetUiDigitalWindowColor(void* window, std::uint32_t argb)
    {
        return Engine::UserInterface::SetDigitalWindowColor(reinterpret_cast<std::uintptr_t>(window), argb) ? 1 : 0;
    }

    void ENGINE_PROTOCOL_CALL PlayUiWindowAnimation(void* window, std::int32_t show)
    {
        Engine::UserInterface::PlayWindowAnimation(reinterpret_cast<std::uintptr_t>(window), show != 0);
    }

    std::int32_t ENGINE_PROTOCOL_CALL RemoveUiChildWindow(void* parent, void* child)
    {
        return Engine::UserInterface::RemoveChildWindow(reinterpret_cast<std::uintptr_t>(parent),
                                                        reinterpret_cast<std::uintptr_t>(child))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReleaseCommunityPatchMemoryLog()
    {
        return Engine::UnavoidableCommunityPatchInjection::ReleaseMemoryLog() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetVehicleSkinCount()
    {
        return vehicleSkinCount;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetUiScreenSize(float* width, float* height)
    {
        float screenWidth = Engine::UserInterface::LayoutWidth;
        float screenHeight = Engine::UserInterface::LayoutHeight;
        const bool known = Engine::UserInterface::GetScreenSize(screenWidth, screenHeight);
        if (width != nullptr)
        {
            *width = screenWidth;
        }
        if (height != nullptr)
        {
            *height = screenHeight;
        }
        return known ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LetVehicleIntoTown(void* town, void* vehicle)
    {
        return Engine::TownHooks::LetVehicleIn(reinterpret_cast<std::uintptr_t>(town), reinterpret_cast<std::uintptr_t>(vehicle))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTownArticles(void* town, EngineProtocolArticle* articles, std::int32_t capacity)
    {
        return Engine::WorkshopHooks::GetArticles(reinterpret_cast<std::uintptr_t>(town), articles, capacity < 0 ? 0 : capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownArticle(void* town, const EngineProtocolArticle* article)
    {
        return article != nullptr && Engine::WorkshopHooks::SetArticle(reinterpret_cast<std::uintptr_t>(town), *article) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTownWarePrice(void* town, std::int32_t prototypeId, std::int32_t stock,
                                                       std::int32_t playerBuys)
    {
        return Engine::WorkshopHooks::GetWarePrice(reinterpret_cast<std::uintptr_t>(town), prototypeId, stock < 0 ? -1 : stock,
                                              playerBuys != 0);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetWorkshopServicePrice(void* town, void* vehicle,
                                                              EngineProtocolWorkshopService service,
                                                              const char* slotName, void* gun, float amount)
    {
        return Engine::WorkshopService::GetPrice(reinterpret_cast<std::uintptr_t>(town),
                                                 reinterpret_cast<std::uintptr_t>(vehicle), service, slotName,
                                                 reinterpret_cast<std::uintptr_t>(gun), amount);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetVehiclePartHealth(void* vehicle, const char* slotName, float* health,
                                                           float* maximum)
    {
        float partHealth = 0.0f;
        float partMaximum = 0.0f;
        if (!Engine::WorkshopService::GetPartHealth(reinterpret_cast<std::uintptr_t>(vehicle), slotName, partHealth,
                                                    partMaximum))
        {
            return 0;
        }
        if (health != nullptr)
        {
            *health = partHealth;
        }
        if (maximum != nullptr)
        {
            *maximum = partMaximum;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehiclePartHealth(void* vehicle, const char* slotName, float health)
    {
        return Engine::WorkshopService::SetPartHealth(reinterpret_cast<std::uintptr_t>(vehicle), slotName, health) ? 1
                                                                                                                   : 0;
    }

    float ENGINE_PROTOCOL_CALL GetVehicleTopSpeed(void* vehicle)
    {
        return Engine::VehicleHooks::GetTopSpeed(reinterpret_cast<std::uintptr_t>(vehicle));
    }

    std::int32_t ENGINE_PROTOCOL_CALL BurnVehicleFuel(void* vehicle, float seconds)
    {
        return Engine::VehicleHooks::BurnFuel(reinterpret_cast<std::uintptr_t>(vehicle), seconds) ? 1 : 0;
    }

    float ENGINE_PROTOCOL_CALL GetLocationRadius(std::uintptr_t location)
    {
        return Engine::LocationHooks::GetRadius(location);
    }

    std::int32_t ENGINE_PROTOCOL_CALL LocationContainsObject(std::uintptr_t location, std::int32_t objectId)
    {
        return Engine::LocationHooks::ContainsObject(location, objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPlayerFuelBurn(std::int32_t burns)
    {
        if (std::string errorMessage; !Engine::VehicleHooks::SetPlayerFuelBurn(burns != 0, errorMessage))
        {
            Log::Write("the player's fuel burn cannot be switched: {}", errorMessage);
            return 0;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleFuel(void* vehicle, float fuel)
    {
        return Engine::WorkshopService::SetFuel(reinterpret_cast<std::uintptr_t>(vehicle), fuel) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetWorkshopSkin(void* vehicle, std::int32_t skin)
    {
        return Engine::WorkshopService::SetSkin(reinterpret_cast<std::uintptr_t>(vehicle), skin) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetWorkshopItemPrice(void* town, std::int32_t prototypeId,
                                                           std::int32_t playerBuys, float condition)
    {
        return Engine::WorkshopHooks::GetItemPrice(reinterpret_cast<std::uintptr_t>(town), prototypeId, playerBuys != 0,
                                              condition);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTownObjectPrice(void* town, std::int32_t objectId, std::int32_t playerBuys)
    {
        return Engine::WorkshopHooks::GetObjectPrice(reinterpret_cast<std::uintptr_t>(town), objectId, playerBuys != 0);
    }

    void* ENGINE_PROTOCOL_CALL GetVehiclePart(void* vehicle, const char* slotName)
    {
        return reinterpret_cast<void*>(Engine::WorkshopService::GetPart(reinterpret_cast<std::uintptr_t>(vehicle), slotName));
    }

    float ENGINE_PROTOCOL_CALL GetItemCondition(void* item)
    {
        return Engine::Inventory::GetItemCondition(reinterpret_cast<std::uintptr_t>(item));
    }

    std::int32_t ENGINE_PROTOCOL_CALL ApplyTestPatch(const char* name)
    {
        return Engine::ApplicationHooks::ApplyTestPatch(name) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetRunWhileInactive(std::int32_t run)
    {
        return Engine::ApplicationHooks::SetRunWhileInactive(run != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetItemInfoLineCount(void* window)
    {
        return Engine::ItemInfo::GetLineCount(reinterpret_cast<std::uintptr_t>(window));
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetItemInfoLine(void* window, std::int32_t index, std::int32_t* kind,
                                                      const char** text)
    {
        std::int32_t lineKind = EngineProtocolItemInfoLine_Other;
        const char* lineText = "";
        const bool found = Engine::ItemInfo::GetLine(reinterpret_cast<std::uintptr_t>(window), index, lineKind, lineText);
        if (kind != nullptr)
        {
            *kind = lineKind;
        }
        if (text != nullptr)
        {
            *text = lineText;
        }
        return found ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetItemInfoLineText(void* window, std::int32_t index, const char* text)
    {
        return Engine::ItemInfo::SetLineText(reinterpret_cast<std::uintptr_t>(window), index, text) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowItemInfoOfSlot(void* window, void* slot)
    {
        return Engine::ItemInfo::ShowSlot(reinterpret_cast<std::uintptr_t>(window), reinterpret_cast<std::uintptr_t>(slot))
                   ? 1
                   : 0;
    }

    void ENGINE_PROTOCOL_CALL PairItemInfoWindows(void* left, void* right)
    {
        Engine::ItemInfo::Pair(reinterpret_cast<std::uintptr_t>(left), reinterpret_cast<std::uintptr_t>(right));
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetItemSlotHighlightPane(void* slot, const char* paneName)
    {
        return Engine::ItemInfo::SetSlotHighlightPane(reinterpret_cast<std::uintptr_t>(slot), paneName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReleaseSingleInstanceMutex()
    {
        return Engine::ApplicationHooks::ReleaseSingleInstanceMutex() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL MoveUiChildWindowToFront(void* parent, void* child)
    {
        return Engine::UserInterface::MoveChildWindowToFront(reinterpret_cast<std::uintptr_t>(parent),
                                                             reinterpret_cast<std::uintptr_t>(child))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetCursorObjectId()
    {
        return Engine::TargetInfo::PickCursorObject();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTargetInfoObject(std::int32_t objectId)
    {
        return Engine::TargetInfo::SetObject(objectId) ? 1 : 0;
    }

    void ENGINE_PROTOCOL_CALL ClearTargetInfoObject()
    {
        Engine::TargetInfo::ClearObject();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPlayerVehicleStandIn(std::int32_t objectId)
    {
        return Engine::PlayerVehicle::SetStandIn(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetPlayerVehicleStandIn()
    {
        return Engine::PlayerVehicle::GetStandInId();
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetOwnPlayerVehicleId()
    {
        return Engine::PlayerVehicle::GetOwnId();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetGameplayInputEnabled(std::int32_t device, std::int32_t enabled)
    {
        return Engine::GameImpulseHooks::SetInputEnabled(device, enabled != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsGameplayInputEnabled(std::int32_t device)
    {
        return Engine::GameImpulseHooks::IsInputEnabled(device) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPlayerActionsBlocked(std::int32_t actions)
    {
        return Engine::GameImpulseHooks::SetActionsBlocked(actions) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetPlayerActionsBlocked()
    {
        return Engine::GameImpulseHooks::GetActionsBlocked();
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsNpcTalkWindowShown()
    {
        return Engine::NpcTalk::IsWindowShown() ? 1 : 0;
    }

    void* ENGINE_PROTOCOL_CALL GetNpcTalkWindow()
    {
        return reinterpret_cast<void*>(Engine::NpcTalk::GetWindow());
    }

    void* ENGINE_PROTOCOL_CALL GetKeyboardWindow()
    {
        return reinterpret_cast<void*>(Engine::UserInterface::GetKeyboardWindow());
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetViewProjection(float* matrix)
    {
        return matrix != nullptr && Engine::Renderer::GetViewProjection(matrix) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RefreshSaveList()
    {
        return Engine::SavedGames::RefreshSaveList() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RepairPlayerTruckInWorkshop(void* town, std::int32_t partObjectId, std::int32_t units)
    {
        return Engine::WorkshopService::Serve(reinterpret_cast<std::uintptr_t>(town), EngineProtocolWorkshopService_Repair,
                                              partObjectId, units)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL InjectKeyboardInput(std::int32_t keyCode, std::int32_t pressed, std::int32_t shift)
    {
        return Engine::InputPlugin::InjectKey(keyCode, pressed != 0, shift != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL InjectMouseInput(std::int32_t deltaX, std::int32_t deltaY, std::int32_t wheel,
                                                       std::uint32_t buttons)
    {
        return Engine::InputPlugin::InjectMouse(deltaX, deltaY, wheel, buttons) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ServePlayerTruckInWorkshop(void* town, std::int32_t service,
                                                                 std::int32_t targetObjectId, std::int32_t units)
    {
        return Engine::WorkshopService::Serve(reinterpret_cast<std::uintptr_t>(town),
                                              static_cast<EngineProtocolWorkshopService>(service), targetObjectId, units)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PlayInterfaceSound(const char* soundName)
    {
        return Engine::UserInterface::PlaySound(soundName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleRamsAsPlayer(std::int32_t objectId, std::int32_t rams)
    {
        return Engine::VehicleHooks::SetRamsAsPlayer(objectId, rams != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PlaceVehicleAtTownPathEnd(void* town, void* vehicle, std::int32_t entering)
    {
        return Engine::TownHooks::PlaceAtPathEnd(reinterpret_cast<std::uintptr_t>(town), reinterpret_cast<std::uintptr_t>(vehicle),
                                            entering != 0)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReturnPlayerToTown(void* town)
    {
        return Engine::TownHooks::ReturnPlayer(reinterpret_cast<std::uintptr_t>(town)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PutCameraAtTown(void* town)
    {
        return Engine::TownHooks::PutCameraAtTown(reinterpret_cast<std::uintptr_t>(town)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowTownWindow(void* town)
    {
        return Engine::TownHooks::ShowWindow(reinterpret_cast<std::uintptr_t>(town)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LeaveTownFromWindow(std::int32_t quick)
    {
        return Engine::TownHooks::LeaveFromWindow(quick != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL DriveVehicleOnTownPath(void* town, void* vehicle, std::int32_t entering)
    {
        return Engine::TownHooks::DriveOnPath(reinterpret_cast<std::uintptr_t>(town), reinterpret_cast<std::uintptr_t>(vehicle),
                                         entering != 0)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehiclePhysicsAnchor(std::int32_t objectId, std::int32_t anchor)
    {
        return Engine::VehicleHooks::SetPhysicsAnchor(objectId, anchor != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL WatchPhysicsObject(std::int32_t objectId, std::int32_t watch)
    {
        return Engine::PhysicObjHooks::Watch(objectId, watch != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoseVehiclePart(std::int32_t vehicleObjectId, const char* slotName,
                                                      std::int32_t wheelIndex, EngineProtocolVehiclePartLoss loss,
                                                      float force)
    {
        return Engine::VehiclePartLoss::Lose(vehicleObjectId, slotName, wheelIndex, loss, force) ? 1 : 0;
    }

    std::uint32_t ENGINE_PROTOCOL_CALL GetVehicleBrokenWheels(std::int32_t vehicleObjectId)
    {
        return Engine::VehiclePartLoss::GetBrokenWheels(vehicleObjectId);
    }

    std::int32_t ENGINE_PROTOCOL_CALL BreakVehicleWheel(std::int32_t vehicleObjectId, std::int32_t wheelIndex)
    {
        return Engine::VehiclePartLoss::BreakWheel(vehicleObjectId, wheelIndex) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PlacePhysicsObject(std::int32_t objectId, const float* position,
                                                         const float* rotation, std::int32_t freeze)
    {
        return position != nullptr && rotation != nullptr &&
                       Engine::PhysicObjHooks::Place(objectId, position, rotation, freeze != 0)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPhysicsObjectPosition(std::int32_t objectId, const float* position)
    {
        return position != nullptr && Engine::PhysicObjHooks::SetPosition(objectId, position) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL HasPlayerVehicleName(std::int32_t objectId)
    {
        return Engine::PlayerVehicle::HasPlayerVehicleName(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsPlayerVehicleCopy(std::int32_t objectId)
    {
        return Engine::PlayerVehicle::IsPlayerVehicleCopy(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetVehiclePartGroups(void* vehicle, const char* slotName,
                                                           EngineProtocolPartGroup* groups, std::int32_t capacity)
    {
        return Engine::VehiclePartDamage::GetGroups(reinterpret_cast<std::uintptr_t>(vehicle), slotName, groups,
                                                    groups != nullptr ? capacity : 0);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehiclePartGroups(void* vehicle, const char* slotName,
                                                           const EngineProtocolPartGroup* groups, std::int32_t count)
    {
        return Engine::VehiclePartDamage::SetGroups(reinterpret_cast<std::uintptr_t>(vehicle), slotName, groups, count) ? 1
                                                                                                                       : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ExchangeVehiclePart(void* town, void* vehicle, std::int32_t partObjectId,
                                                          const std::int32_t* soldIds, std::int32_t soldCount)
    {
        return Engine::WorkshopHooks::ExchangePart(reinterpret_cast<std::uintptr_t>(town),
                                              reinterpret_cast<std::uintptr_t>(vehicle),
                                              Engine::ObjContainerHooks::FindObject(partObjectId), soldIds, soldCount)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ExchangeVehiclePartMoving(void* town, void* vehicle, std::int32_t partObjectId,
                                                                const std::int32_t* soldIds, std::int32_t soldCount,
                                                                const EngineProtocolSlotMove* moves,
                                                                std::int32_t moveCount)
    {
        return Engine::WorkshopHooks::ExchangePart(reinterpret_cast<std::uintptr_t>(town),
                                              reinterpret_cast<std::uintptr_t>(vehicle),
                                              Engine::ObjContainerHooks::FindObject(partObjectId), soldIds, soldCount,
                                              moves, moveCount)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleSlotPart(void* vehicle, const char* slotName, std::int32_t partObjectId)
    {
        const std::uintptr_t part = Engine::ObjContainerHooks::FindObject(partObjectId);
        return part != 0 && Engine::Inventory::PutLoosePart(reinterpret_cast<std::uintptr_t>(vehicle), slotName, part) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL MoveVehicleSlotPart(void* from, const char* fromSlot, void* to, const char* toSlot)
    {
        return fromSlot != nullptr && toSlot != nullptr &&
                       Engine::Inventory::MoveSlotPart(reinterpret_cast<std::uintptr_t>(from), fromSlot,
                                                       reinterpret_cast<std::uintptr_t>(to), toSlot)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL FindFreePlace(const float* center, float radius, float* place)
    {
        return center != nullptr && place != nullptr && radius > 0.0f &&
                       Engine::PhysicObjHooks::FindFreePlace(center, radius, place)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsInterfaceObject(std::int32_t objectId)
    {
        // the objects are known while creation and removal are patched
        if (std::string errorMessage; !Engine::InstallHooks(EngineProtocolEvent_ObjectCreated, errorMessage) ||
                                      !Engine::InstallHooks(EngineProtocolEvent_ObjectRemoved, errorMessage))
        {
            Log::Write("interface objects cannot be told: {}", errorMessage);
            return 0;
        }
        return Engine::ObjContainerHooks::IsInterfaceObject(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetQuestStates(EngineProtocolQuestState* states, std::int32_t capacity)
    {
        return Engine::Quests::GetStates(states, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetQuestState(const EngineProtocolQuestState* state, std::int32_t notify)
    {
        return state != nullptr && Engine::Quests::SetState(*state, notify != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetQuestItems(const char** prototypeNames, std::int32_t capacity)
    {
        return Engine::Story::GetQuestItems(prototypeNames, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL ChangeQuestItem(const char* prototypeName, std::int32_t add)
    {
        return prototypeName != nullptr && Engine::Story::ChangeQuestItem(prototypeName, add != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTriggerVariables(std::int32_t triggerObjectId,
                                                          EngineProtocolTriggerVariable* variables, std::int32_t capacity)
    {
        return Engine::Story::GetTriggerVariables(triggerObjectId, variables, capacity);
    }

    void* ENGINE_PROTOCOL_CALL GetTownStorage(void* town, EngineProtocolStorageKind kind)
    {
        return reinterpret_cast<void*>(Engine::TownStorages::GetStorage(reinterpret_cast<std::uintptr_t>(town), kind));
    }

    std::int32_t ENGINE_PROTOCOL_CALL PutIntoTownStorage(void* town, std::int32_t objectId,
                                                         EngineProtocolStorageKind kind, std::int32_t placeX,
                                                         std::int32_t placeY)
    {
        return Engine::TownStorages::PutIntoStorage(reinterpret_cast<std::uintptr_t>(town), objectId, kind, placeX,
                                                    placeY)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RemoveRepositoryObject(std::int32_t objectId)
    {
        return Engine::TownStorages::RemoveRepositoryObject(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReplaceRepositoryObject(std::int32_t objectId, std::int32_t replacementId)
    {
        return Engine::Inventory::ReplaceObject(objectId, replacementId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownStoragesFilledByGame(std::int32_t filled)
    {
        if (std::string errorMessage; !Engine::TownStorages::SetFilledByGame(filled != 0, errorMessage))
        {
            Log::Write("storages: the level's storages cannot be left empty: {}", errorMessage);
            return 0;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetObjectAffixes(std::int32_t objectId, std::int32_t* affixIds,
                                                       std::int32_t capacity)
    {
        return Engine::TownStorages::GetAffixes(objectId, affixIds, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL ApplyObjectAffix(std::int32_t objectId, std::int32_t affixId)
    {
        return Engine::TownStorages::ApplyAffix(objectId, affixId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SaveObjectXml(std::int32_t objectId, char* buffer, std::int32_t capacity)
    {
        const std::optional<std::string> text = Engine::ObjectXml::Save(Engine::ObjContainerHooks::FindObject(objectId));
        return text ? CopyData(*text, buffer, capacity) : -1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoadObjectXml(const char* text, std::int32_t length, const char* name)
    {
        return text != nullptr && length > 0
                   ? Engine::ObjectXml::Load(std::string_view(text, static_cast<std::size_t>(length)), name)
                   : -1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoadSavedObjectXml(const char* text, std::int32_t length, const char* name)
    {
        return text != nullptr && length > 0
                   ? Engine::ObjectXml::Load(std::string_view(text, static_cast<std::size_t>(length)), name, true)
                   : -1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RestoreObjectAsSold(std::int32_t objectId)
    {
        return Engine::WorkshopHooks::RestoreAsSold(Engine::ObjContainerHooks::FindObject(objectId)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetItemCondition(void* item, float condition)
    {
        return Engine::TownStorages::SetItemCondition(reinterpret_cast<std::uintptr_t>(item), condition) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetSideRange(std::int32_t* minimum, std::int32_t* maximum)
    {
        std::int32_t first = 0;
        std::int32_t last = 0;
        if (!Engine::RelationshipHooks::GetSideRange(first, last))
        {
            return 0;
        }
        if (minimum != nullptr)
        {
            *minimum = first;
        }
        if (maximum != nullptr)
        {
            *maximum = last;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTolerance(std::int32_t belong1, std::int32_t belong2, float* tolerance)
    {
        float value = 0.0f;
        if (!Engine::RelationshipHooks::GetTolerance(belong1, belong2, value))
        {
            return 0;
        }
        if (tolerance != nullptr)
        {
            *tolerance = value;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTolerance(std::int32_t belong1, std::int32_t belong2, float tolerance)
    {
        return Engine::RelationshipHooks::SetTolerance(belong1, belong2, tolerance) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleAngersSides(std::int32_t objectId, std::int32_t angers)
    {
        return Engine::RelationshipHooks::SetAngersSides(objectId, angers != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL TalkWithNpc(std::int32_t npcObjectId)
    {
        return Engine::NpcTalk::TalkWithNpc(npcObjectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowNpcTalk(std::int32_t npcObjectId)
    {
        return Engine::NpcTalk::ShowTalk(npcObjectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDialogReply(const char* replyName, EngineProtocolDialogReply* reply)
    {
        return reply != nullptr && Engine::NpcTalk::GetReply(replyName, *reply) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL FireVehicleGun(void* vehicle, const char* slotName, std::int32_t fire)
    {
        return Engine::GunHooks::FireVehicleGun(reinterpret_cast<std::uintptr_t>(vehicle), slotName, fire != 0) ? 1 : 0;
    }

    // A reply name list into names: 1 written (count for a list), 0 none, -1 too small.
    std::int32_t WriteNames(const std::vector<std::string>& values, char* names, std::int32_t size, bool list)
    {
        if (names == nullptr || size <= 0)
        {
            return -1;
        }
        std::string joined;
        for (const std::string& value : values)
        {
            joined += (joined.empty() ? "" : "\n") + value;
        }
        if (joined.size() + 1 > static_cast<std::size_t>(size))
        {
            names[0] = '\0';
            return -1;
        }
        std::copy(joined.begin(), joined.end(), names);
        names[joined.size()] = '\0';
        return list ? static_cast<std::int32_t>(values.size()) : (joined.empty() ? 0 : 1);
    }

    Engine::DialogChoices::Player ToDialogPlayer(const EngineProtocolDialogPlayer* player)
    {
        return player != nullptr ? Engine::DialogChoices::Player{player->vehicleObjectId, player->money}
                                 : Engine::DialogChoices::Player{};
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDialogHello(std::int32_t npcObjectId, const EngineProtocolDialogPlayer* player,
                                                     char* names, std::int32_t size)
    {
        const std::string name = Engine::DialogChoices::GetHello(npcObjectId, ToDialogPlayer(player));
        return WriteNames(name.empty() ? std::vector<std::string>{} : std::vector<std::string>{name}, names, size, false);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDialogAnswer(std::int32_t npcObjectId, const char* pickName,
                                                      const EngineProtocolDialogPlayer* player, char* names, std::int32_t size)
    {
        const std::string name = Engine::DialogChoices::GetAnswer(npcObjectId, pickName, ToDialogPlayer(player));
        return WriteNames(name.empty() ? std::vector<std::string>{} : std::vector<std::string>{name}, names, size, false);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDialogReplies(std::int32_t npcObjectId, const char* lineName,
                                                       const EngineProtocolDialogPlayer* player, char* names, std::int32_t size)
    {
        return WriteNames(Engine::DialogChoices::GetReplies(npcObjectId, lineName, ToDialogPlayer(player)), names, size, true);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDialogJobLine(std::int32_t npcObjectId, std::int32_t questObjectId,
                                                       const EngineProtocolDialogPlayer* player, char* names, std::int32_t size)
    {
        const std::string name = Engine::DialogChoices::GetJobLine(npcObjectId, questObjectId, ToDialogPlayer(player));
        return WriteNames(name.empty() ? std::vector<std::string>{} : std::vector<std::string>{name}, names, size, false);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetDialogSelection(std::int32_t npcObjectId, const char* npcLine, const char* replyNames,
                                                         const EngineProtocolDialogJobLine* jobLines, std::int32_t jobLineCount)
    {
        std::vector<std::string> replies;
        for (std::string_view rest = replyNames != nullptr ? replyNames : ""; !rest.empty();)
        {
            const std::size_t end = rest.find('\n');
            if (const std::string_view name = rest.substr(0, end); !name.empty())
            {
                replies.emplace_back(name);
            }
            rest = end == std::string_view::npos ? std::string_view() : rest.substr(end + 1);
        }
        std::vector<Engine::DialogChoices::JobLine> jobs;
        for (std::int32_t index = 0; jobLines != nullptr && index < jobLineCount; ++index)
        {
            const EngineProtocolDialogJobLine& line = jobLines[index];
            jobs.push_back({line.questObjectId, std::string(line.replyName, strnlen(line.replyName, sizeof(line.replyName)))});
        }
        return Engine::DialogChoices::SetSelection(npcObjectId, npcLine != nullptr ? npcLine : "", std::move(replies),
                                                   std::move(jobs))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RunDialogReplyResultEffects(std::int32_t npcObjectId, const char* replyName,
                                                                  std::int32_t* effects)
    {
        std::int32_t found = 0;
        const bool ran = Engine::NpcTalk::RunReplyResult(npcObjectId, replyName, &found);
        if (effects != nullptr)
        {
            *effects = found;
        }
        return ran ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsDynamicDialogReply(const char* replyName)
    {
        return Engine::NpcTalk::IsDynamicReply(replyName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RunDialogReplyResult(std::int32_t npcObjectId, const char* replyName)
    {
        return Engine::NpcTalk::RunReplyResult(npcObjectId, replyName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL OpenTradeWindow(void* town, void* vehicle, std::int32_t tradedObjectId,
                                                           std::int32_t tradeVehicleObjectId)
    {
        return Engine::TradeWindow::Open(reinterpret_cast<std::uintptr_t>(town),
                                              reinterpret_cast<std::uintptr_t>(vehicle), tradedObjectId,
                                              tradeVehicleObjectId);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTradeWindowPrice(std::int32_t windowId, void* vehicle, std::int32_t* price)
    {
        return price != nullptr &&
                       Engine::TradeWindow::GetPrice(windowId, reinterpret_cast<std::uintptr_t>(vehicle), *price)
                   ? 1
                   : 0;
    }

    void ENGINE_PROTOCOL_CALL CloseTradeWindow(std::int32_t windowId)
    {
        Engine::TradeWindow::Close(windowId);
    }

    std::int32_t ENGINE_PROTOCOL_CALL DealInTradeWindow(std::int32_t windowId, void* town, void* vehicle)
    {
        return Engine::TradeWindow::Deal(windowId, reinterpret_cast<std::uintptr_t>(town),
                                         reinterpret_cast<std::uintptr_t>(vehicle))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RunNpcScript(std::int32_t npcObjectId, const char* script)
    {
        return Engine::NpcTalk::RunNpcScript(npcObjectId, script) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PickDialogReply(const char* replyName)
    {
        return Engine::NpcTalk::PickReply(replyName) ? 1 : 0;
    }

    void* ENGINE_PROTOCOL_CALL GetDialogWindow(std::int32_t part)
    {
        return reinterpret_cast<void*>(Engine::NpcTalk::GetDialogWindow(part));
    }

    std::int32_t ENGINE_PROTOCOL_CALL HighlightDialogReply(const char* replyName, std::int32_t index,
                                                           std::int32_t highlighted)
    {
        return Engine::NpcTalk::HighlightReply(replyName, index, highlighted != 0) ? 1 : 0;
    }

    std::uint32_t ENGINE_PROTOCOL_CALL GetDialogReplyColor(std::int32_t hovered)
    {
        return Engine::NpcTalk::GetReplyColor(hovered != 0);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDynamicQuests(EngineProtocolDynamicQuest* quests, std::int32_t capacity)
    {
        return Engine::DynamicQuestHooks::GetAll(quests, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDynamicQuest(std::int32_t questId, EngineProtocolDynamicQuest* quest)
    {
        return quest != nullptr && Engine::DynamicQuestHooks::Get(questId, *quest) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL CreateDynamicQuest(std::int32_t type, std::int32_t targetId, std::int32_t hirerId,
                                                         std::int32_t reward)
    {
        return Engine::DynamicQuestHooks::Create(type, targetId, hirerId, reward);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetDynamicQuestStatus(std::int32_t questId, EngineProtocolDynamicQuestStatus status)
    {
        return Engine::DynamicQuestHooks::SetStatus(questId, status) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetDynamicQuestLogicDisabled(std::int32_t questId, std::int32_t disabled)
    {
        return Engine::DynamicQuestHooks::SetLogicDisabled(questId, disabled != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL FailDynamicQuest(std::int32_t questId)
    {
        return Engine::DynamicQuestHooks::Fail(questId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetConvoyTeamKept(std::int32_t questId, std::int32_t kept)
    {
        return Engine::DynamicQuestHooks::SetConvoyTeamKept(questId, kept != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetDynamicQuestVehicles(std::int32_t questId, const std::int32_t* vehicleIds,
                                                              std::int32_t count)
    {
        return Engine::DynamicQuestHooks::SetVehicles(questId, vehicleIds, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetDynamicQuestHuntTime(std::int32_t questId, float* seconds)
    {
        return seconds != nullptr && Engine::DynamicQuestHooks::GetHuntTime(questId, *seconds) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetDynamicQuestHuntTime(std::int32_t questId, float seconds)
    {
        return Engine::DynamicQuestHooks::SetHuntTime(questId, seconds) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoadSavedGame(const char* saveName)
    {
        return Engine::SavedGames::LoadGame(saveName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetSoundVolumeScale(float scale)
    {
        return Engine::Headless::SetVolumeScale(scale) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetCrashFilesSuffix(const char* suffix)
    {
        std::string errorMessage;
        if (suffix == nullptr || !Engine::CrashFiles::SetSuffix(suffix, errorMessage))
        {
            Log::Write("crash files keep their names: {}", suffix == nullptr ? "no suffix" : errorMessage);
            return 0;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetCellsOnScreen(const EngineProtocolCameraView* views, std::uint32_t count)
    {
        return Engine::OnScreenCells::Set(views, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReplayBossDamage(void* object, const EngineProtocolBossDamage* damage)
    {
        return damage != nullptr && Engine::BossHooks::ReplayDamage(reinterpret_cast<std::uintptr_t>(object), *damage) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PlayBossAction(void* object, const char* partName, std::int32_t action,
                                                     std::int32_t force)
    {
        return Engine::BossHooks::PlayAction(reinterpret_cast<std::uintptr_t>(object), partName, action, force != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ExplodeBossLoad(void* object)
    {
        return Engine::BossHooks::ExplodeLoad(reinterpret_cast<std::uintptr_t>(object)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL TurnBossArm(void* object, const float* direction)
    {
        return Engine::BossHooks::TurnArm(reinterpret_cast<std::uintptr_t>(object), direction) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetBossProgress(void* object, std::int32_t* state, std::int32_t* explodedLoads)
    {
        std::int32_t readState = 0;
        std::int32_t readLoads = 0;
        if (!Engine::BossHooks::GetProgress(reinterpret_cast<std::uintptr_t>(object), readState, readLoads))
        {
            return 0;
        }
        if (state != nullptr)
        {
            *state = readState;
        }
        if (explodedLoads != nullptr)
        {
            *explodedLoads = readLoads;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetBossProgress(void* object, std::int32_t state, std::int32_t explodedLoads)
    {
        return Engine::BossHooks::SetProgress(reinterpret_cast<std::uintptr_t>(object), state, explodedLoads) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL HoldBossLoad(void* object, std::int32_t loadId, float step)
    {
        return Engine::BossHooks::HoldLoad(reinterpret_cast<std::uintptr_t>(object), loadId, step) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RunVehicleContact(const EngineProtocolVehicleContact* contact)
    {
        return contact != nullptr && Engine::VehicleHooks::RunContact(*contact) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ApplyVehicleGadgetsToPart(void* vehicle, std::int32_t partObjectId, std::int32_t on)
    {
        return Engine::Inventory::ApplyGadgetsToPart(reinterpret_cast<std::uintptr_t>(vehicle), partObjectId, on != 0) ? 1
                                                                                                                         : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetObjectDead(std::int32_t objectId)
    {
        const std::uintptr_t object = objectId >= 0 ? Engine::ObjContainerHooks::FindObject(objectId) : 0;
        if (object == 0)
        {
            return 0;
        }
        hta::Obj::At(object)->SetDead();  // its notice and game event only the first time: a second call is harmless
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetHeadless(std::int32_t headless)
    {
        std::string errorMessage;
        if (!Engine::Headless::Set(headless != 0, errorMessage))
        {
            Log::Write("headless {}: {}", headless != 0 ? "on" : "off", errorMessage);
            return 0;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ExchangeVehicle(void* town, void* vehicle, std::int32_t truckObjectId,
                                                      const std::int32_t* soldIds, std::int32_t soldCount)
    {
        return Engine::WorkshopHooks::ExchangeTruck(reinterpret_cast<std::uintptr_t>(town),
                                               reinterpret_cast<std::uintptr_t>(vehicle),
                                               Engine::ObjContainerHooks::FindObject(truckObjectId), soldIds, soldCount)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowQuestInLog(const char* questName)
    {
        return questName != nullptr && Engine::Quests::ShowInLog(questName) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL BuyVehicleSlotPart(void* town, void* vehicle, const char* slotName,
                                                         std::int32_t partObjectId)
    {
        return Engine::WorkshopHooks::BuySlotPart(reinterpret_cast<std::uintptr_t>(town),
                                             reinterpret_cast<std::uintptr_t>(vehicle), slotName,
                                             Engine::ObjContainerHooks::FindObject(partObjectId))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SellVehicleSlotPart(void* town, void* vehicle, const char* slotName)
    {
        return Engine::WorkshopHooks::SellSlotPart(reinterpret_cast<std::uintptr_t>(town),
                                              reinterpret_cast<std::uintptr_t>(vehicle), slotName);
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReplayVehiclePartHit(void* vehicle, const char* slotName,
                                                           const EngineProtocolPartHit* hit)
    {
        return slotName != nullptr && hit != nullptr &&
                       Engine::VehiclePartDamage::ReplayHit(reinterpret_cast<std::uintptr_t>(vehicle), slotName, *hit)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL OpenVehicleGround(void* vehicle, const std::int32_t* chestIds, std::int32_t count)
    {
        return Engine::Inventory::OpenGround(reinterpret_cast<std::uintptr_t>(vehicle), chestIds, count);
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsTownLeaveAsked(const char* townName, const char* levelName)
    {
        const std::optional<bool> asked = Engine::TownHooks::IsLeaveAsked(townName, levelName);
        return asked ? (*asked ? 1 : 0) : -1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownLeaveAsked(const char* townName, const char* levelName, std::int32_t asked)
    {
        return Engine::TownHooks::SetLeaveAsked(townName, levelName, asked != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetCinematicLine(std::int32_t lineId, float* time, char* voice, std::int32_t capacity)
    {
        float lineTime = 0.0f;
        std::string voiceFile;
        if (!Engine::CinematicHooks::GetLine(lineId, lineTime, voiceFile))
        {
            return 0;
        }
        if (time != nullptr)
        {
            *time = lineTime;
        }
        if (voice != nullptr && capacity > 0)
        {
            const std::size_t length = std::min(voiceFile.size(), static_cast<std::size_t>(capacity - 1));
            voiceFile.copy(voice, length);
            voice[length] = '\0';
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetScriptPausing(std::int32_t enabled)
    {
        std::string errorMessage;
        if (!Engine::ScriptThreads::SetEnabled(enabled != 0, errorMessage))
        {
            Log::Write("script pausing NOT on: {}", errorMessage);
            return 0;
        }
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ResumeScript(std::int32_t script, std::int32_t answer)
    {
        return Engine::ScriptThreads::Resume(script, answer) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL DropScript(std::int32_t script)
    {
        return Engine::ScriptThreads::Drop(script) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL FillVehicleGround(void* vehicle)
    {
        return Engine::Inventory::FillGround(reinterpret_cast<std::uintptr_t>(vehicle)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL CloseVehicleGround(void* vehicle)
    {
        return Engine::Inventory::CloseGround(reinterpret_cast<std::uintptr_t>(vehicle)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RefreshInventoryTruckWindows(void* vehicle)
    {
        return Engine::Inventory::RefreshTruckWindows(reinterpret_cast<std::uintptr_t>(vehicle)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RefreshRepositoryViews(void* repository)
    {
        return Engine::Inventory::RefreshRepositoryViews(reinterpret_cast<std::uintptr_t>(repository)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ForgetObjectChest(std::int32_t objectId)
    {
        return Engine::Inventory::ForgetChest(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetVehicleGadgets(void* vehicle, std::int32_t* slots, std::int32_t* objectIds,
                                                        std::int32_t capacity)
    {
        return Engine::Inventory::GetGadgets(reinterpret_cast<std::uintptr_t>(vehicle), slots, objectIds, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL TakeVehicleGadget(void* vehicle, std::int32_t slot, void* repository)
    {
        return Engine::Inventory::TakeGadget(reinterpret_cast<std::uintptr_t>(vehicle), slot,
                                             reinterpret_cast<std::uintptr_t>(repository));
    }

    std::int32_t ENGINE_PROTOCOL_CALL PutVehicleGadget(void* vehicle, std::int32_t slot, void* repository,
                                                       std::int32_t gadgetObjectId)
    {
        return Engine::Inventory::PutGadget(reinterpret_cast<std::uintptr_t>(vehicle), slot,
                                            reinterpret_cast<std::uintptr_t>(repository), gadgetObjectId)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsTownOriginalObject(void* town, std::int32_t objectId)
    {
        return Engine::TownStorages::IsOriginalObject(reinterpret_cast<std::uintptr_t>(town), objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ReplaceTownOriginalObject(void* town, std::int32_t objectId,
                                                                std::int32_t replacementId)
    {
        return Engine::TownStorages::ReplaceOriginalObject(reinterpret_cast<std::uintptr_t>(town), objectId,
                                                           replacementId)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RemoveRepositoryItems(void* repository, std::int32_t prototypeId, std::int32_t amount)
    {
        return Engine::Inventory::RemoveItems(reinterpret_cast<std::uintptr_t>(repository), prototypeId, amount);
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddRepositoryObject(void* repository, std::int32_t objectId)
    {
        return Engine::Inventory::PutIn(reinterpret_cast<std::uintptr_t>(repository), objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowVehicle(std::int32_t objectId)
    {
        return Engine::VehicleHooks::Show(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL MoveRepositoryItems(void* from, void* to, std::int32_t prototypeId,
                                                          std::int32_t amount)
    {
        return Engine::Inventory::MoveItems(reinterpret_cast<std::uintptr_t>(from), reinterpret_cast<std::uintptr_t>(to),
                                            prototypeId, amount);
    }

    std::int32_t ENGINE_PROTOCOL_CALL TakeVehicleSlotPart(void* vehicle, const char* slotName, void* repository)
    {
        return Engine::Inventory::TakeSlotPart(reinterpret_cast<std::uintptr_t>(vehicle), slotName,
                                               reinterpret_cast<std::uintptr_t>(repository));
    }

    std::int32_t ENGINE_PROTOCOL_CALL PutVehicleSlotPart(void* vehicle, const char* slotName, void* repository,
                                                         std::int32_t partObjectId)
    {
        return Engine::Inventory::PutSlotPart(reinterpret_cast<std::uintptr_t>(vehicle), slotName,
                                              reinterpret_cast<std::uintptr_t>(repository), partObjectId)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PickDialogJobReply(const char* replyName, std::int32_t questObjectId)
    {
        return Engine::NpcTalk::PickJobReply(replyName, questObjectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SellTownItem(void* town, std::int32_t objectId)
    {
        return Engine::WorkshopHooks::SellItem(reinterpret_cast<std::uintptr_t>(town), objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SellTownWares(void* town, std::int32_t prototypeId, std::int32_t count)
    {
        return Engine::WorkshopHooks::SellWares(reinterpret_cast<std::uintptr_t>(town), prototypeId, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddVehicleObject(void* vehicle, std::int32_t objectId)
    {
        return Engine::RepositoryHooks::AddVehicleObject(reinterpret_cast<std::uintptr_t>(vehicle), objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL MoveRepositoryObject(std::int32_t objectId, void* to)
    {
        return Engine::Inventory::MoveObject(objectId, reinterpret_cast<std::uintptr_t>(to)) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL TakeFromChests(void* vehicle, std::int32_t* groundCount)
    {
        return Engine::Inventory::TakeFromChests(reinterpret_cast<std::uintptr_t>(vehicle), groundCount);
    }

    std::int32_t ENGINE_PROTOCOL_CALL OpenInventoryWindow()
    {
        return Engine::Inventory::OpenWindow() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetSettingsPage(EngineProtocolExtension* self, const char* title,
                                                      EngineProtocolSettingChangedFunction function, void* context)
    {
        // the Options' Extensions tab, with the first page
        if (std::string errorMessage; !Engine::OptionsWindow::Install(errorMessage))
        {
            Log::Write("{}: settings not shown in the game's Options: {}", GetExtensionName(self), errorMessage);
        }
        return SettingsRegistry::SetPage(self, GetExtensionName(self), title != nullptr ? title : "", function,
                                         context)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddSetting(EngineProtocolExtension* self, const EngineProtocolSetting* setting)
    {
        // an extension built for an older API passes the fields it knew (size): the later ones keep their defaults
        constexpr std::size_t required = offsetof(EngineProtocolSetting, label) + sizeof(EngineProtocolSetting::label);
        if (setting == nullptr || setting->size < required)
        {
            Log::Write("{}: setting refused (no description, or no id and label)", GetExtensionName(self));
            return 0;
        }
        EngineProtocolSetting known{};
        std::memcpy(&known, setting, std::min<std::size_t>(setting->size, sizeof(known)));
        known.size = sizeof(known);
        return SettingsRegistry::AddSetting(self, known) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetSettingValue(EngineProtocolExtension* self, const char* settingId,
                                                      std::int32_t defaultValue)
    {
        return settingId != nullptr ? SettingsRegistry::GetValue(self, settingId, defaultValue) : defaultValue;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetSettingValue(EngineProtocolExtension* self, const char* settingId,
                                                      std::int32_t value)
    {
        if (settingId == nullptr || !SettingsRegistry::SetValue(self, settingId, value))
        {
            return 0;
        }
        Engine::OptionsWindow::ShowValues();
        return 1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddExtensionTexts(EngineProtocolExtension* self, const char* language)
    {
        if (self == nullptr)
        {
            return 0;
        }
        const std::string folder = "data\\extensions\\" + self->name + "\\text";
        return Engine::Texts::AddExtensionTexts(std::filesystem::path(gameDirectoryText), folder,
                                                language != nullptr ? language : "")
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL AddExtensionTextFolder(EngineProtocolExtension* self, const char* folder)
    {
        // a folder of the extension's own, never one out of it
        if (self == nullptr || folder == nullptr || std::string_view(folder).find("..") != std::string_view::npos)
        {
            return 0;
        }
        const std::string path = "data\\extensions\\" + self->name + "\\" + folder;
        return Engine::Texts::AddExtensionTexts(std::filesystem::path(gameDirectoryText), path, "") ? 1 : 0;
    }

    const char* ENGINE_PROTOCOL_CALL GetText(const char* id)
    {
        return Engine::Texts::Find(id);
    }

    const char* ENGINE_PROTOCOL_CALL GetGameLanguage()
    {
        return Engine::Texts::GetGameLanguage();
    }

    std::int32_t ENGINE_PROTOCOL_CALL SkipCinematic(std::int32_t townCinematicToo)
    {
        return Engine::CinematicHooks::Skip(townCinematicToo != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetCinematicLineSkip(std::int32_t enabled)
    {
        if (std::string errorMessage; !Engine::CinematicHooks::SetLineSkip(enabled != 0, errorMessage))
        {
            Log::Write("the cinematic's line skip key cannot be switched: {}", errorMessage);
            return 0;
        }
        return 1;
    }

    void ENGINE_PROTOCOL_CALL SetCinematicEndHeld(std::int32_t held)
    {
        Engine::CinematicHooks::SetEndHeld(held != 0);
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetPhysicsObjectSolid(std::int32_t objectId, std::int32_t solid)
    {
        return Engine::VehicleHooks::SetSolid(objectId, solid != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SendObjectDeadNotice(std::int32_t objectId)
    {
        return Engine::ApplicationHooks::SendObjectDeadNotice(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetTownPrices(std::int32_t index, char* levelName, std::int32_t levelNameCapacity,
                                                    char* townName, std::int32_t townNameCapacity,
                                                    EngineProtocolTownPrice* prices, std::int32_t capacity)
    {
        std::string level;
        std::string town;
        std::vector<EngineProtocolTownPrice> read;
        if (!Engine::MapInfo::GetTownPrices(index, level, town, read))
        {
            return -1;
        }
        CopyName(level, levelName, levelNameCapacity);
        CopyName(town, townName, townNameCapacity);
        if (prices != nullptr && capacity > 0)
        {
            std::copy_n(read.begin(), std::min(read.size(), static_cast<std::size_t>(capacity)), prices);
        }
        return static_cast<std::int32_t>(read.size());
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetTownPrices(const char* levelName, const char* townName,
                                                    const EngineProtocolTownPrice* prices, std::int32_t count)
    {
        return Engine::MapInfo::SetTownPrices(levelName, townName, prices, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL TakeFromChestsTaken(void* vehicle, std::int32_t* groundCount,
                                                          std::int32_t* takenIds, std::int32_t capacity)
    {
        std::vector<std::int32_t> ids;
        const std::int32_t taken =
            Engine::Inventory::TakeFromChests(reinterpret_cast<std::uintptr_t>(vehicle), groundCount, &ids);
        if (takenIds != nullptr && capacity > 0)
        {
            std::copy_n(ids.begin(), std::min(ids.size(), static_cast<std::size_t>(capacity)), takenIds);
        }
        return taken;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowItemPickupMessage(std::int32_t prototypeId)
    {
        return Engine::Inventory::ShowItemPickupMessage(prototypeId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ShowItemsLeftMessage()
    {
        return Engine::Inventory::ShowItemsLeftMessage() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetMoveOutWatchers(const std::int32_t* objectIds, std::int32_t count)
    {
        return Engine::CaravanTeamHooks::SetMoveOutWatchers(objectIds, count) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsPrototypeAbstract(std::int32_t prototypeId)
    {
        return Engine::ObjContainerHooks::IsPrototypeAbstract(prototypeId) ? 1 : 0;
    }

    // a prototype's name: -1 for an unknown id
    std::int32_t CopyPrototypeText(std::int32_t prototypeId, std::string_view text, char* buffer, std::int32_t capacity)
    {
        return Engine::ObjContainerHooks::GetPrototype(prototypeId) != 0 ? CopyName(text, buffer, capacity) : -1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetPrototypeParentName(std::int32_t prototypeId, char* buffer, std::int32_t capacity)
    {
        return CopyPrototypeText(prototypeId, Engine::ObjContainerHooks::GetPrototypeParentName(prototypeId), buffer, capacity);
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetPrototypeResourceTypeName(std::int32_t prototypeId, char* buffer,
                                                                   std::int32_t capacity)
    {
        return CopyPrototypeText(prototypeId, Engine::ObjContainerHooks::GetPrototypeResourceTypeName(prototypeId), buffer,
                                 capacity);
    }

    float ENGINE_PROTOCOL_CALL GetRocketLockTimeout()
    {
        return Engine::Shots::GetLockTimeout();
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsLockableTarget(std::int32_t objectId)
    {
        return Engine::VehicleHooks::IsLockableTarget(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL PartFitsVehicleSlot(std::int32_t vehicleObjectId, const char* slotName,
                                                          std::int32_t partPrototypeId)
    {
        return Engine::VehicleHooks::PartFitsSlot(vehicleObjectId, slotName, partPrototypeId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SaveJournalXml(EngineProtocolJournalEntryKind kind, char* buffer,
                                                     std::int32_t capacity)
    {
        const std::optional<std::string> text = Engine::Story::SaveJournal(kind);
        return text ? CopyData(*text, buffer, capacity) : -1;
    }

    std::int32_t ENGINE_PROTOCOL_CALL LoadJournalXml(EngineProtocolJournalEntryKind kind, const char* text,
                                                     std::int32_t length)
    {
        return text != nullptr && length > 0 &&
                       Engine::Story::LoadJournal(kind, std::string_view(text, static_cast<std::size_t>(length)))
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleGhost(std::int32_t objectId, std::int32_t ghost)
    {
        return Engine::VehicleHooks::SetGhost(objectId, ghost != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleAiIgnored(std::int32_t objectId, std::int32_t ignored)
    {
        return Engine::VehicleHooks::SetAiIgnored(objectId, ignored != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL RemoveVehicleGhostWhenPossible(std::int32_t objectId)
    {
        return Engine::VehicleHooks::RemoveGhostWhenPossible(objectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL SetVehicleHidden(std::int32_t objectId, std::int32_t hidden)
    {
        return Engine::VehicleHooks::SetHidden(objectId, hidden != 0) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetInventoryWindowVehicleId()
    {
        return Engine::Inventory::GetWindowVehicleId();
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsDraggingItem()
    {
        return Engine::Inventory::IsDraggingItem() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL FillInventoryWindow()
    {
        return Engine::Inventory::FillWindow() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL MakeTradeVehicle(void* vehicle, std::int32_t partObjectId)
    {
        return Engine::WorkshopHooks::MakeTradeVehicle(reinterpret_cast<std::uintptr_t>(vehicle),
                                                  Engine::ObjContainerHooks::FindObject(partObjectId));
    }

    std::int32_t ENGINE_PROTOCOL_CALL DeleteTradeVehicle(std::int32_t tradeVehicleObjectId)
    {
        return Engine::WorkshopHooks::DeleteTradeVehicle(tradeVehicleObjectId) ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL ExchangeVehiclePartWith(void* town, void* vehicle,
                                                              std::int32_t tradeVehicleObjectId,
                                                              const std::int32_t* soldIds, std::int32_t soldCount)
    {
        return Engine::WorkshopHooks::ExchangePartWith(reinterpret_cast<std::uintptr_t>(town),
                                                  reinterpret_cast<std::uintptr_t>(vehicle), tradeVehicleObjectId,
                                                  soldIds, soldCount)
                   ? 1
                   : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL IsRemovingObjects()
    {
        return Engine::ObjContainerHooks::HasRemovedObjects() ? 1 : 0;
    }

    std::int32_t ENGINE_PROTOCOL_CALL DeleteRemovedObjects()
    {
        return Engine::ObjContainerHooks::DeleteRemovedObjects() ? 1 : 0;
    }

    const char* ENGINE_PROTOCOL_CALL GetOverflowChestPrototype()
    {
        return &hta::Chest::OverflowPrototypeName();
    }

    std::int32_t ENGINE_PROTOCOL_CALL GetGameFileRedirect(const char* name, char* buffer, std::int32_t capacity)
    {
        return name != nullptr ? CopyName(Engine::GameFiles::GetRedirect(name), buffer, capacity) : 0;
    }

    void* Address(std::uintptr_t address)
    {
        return reinterpret_cast<void*>(address);
    }
}

const EngineProtocolApi& ApiTable::Build(const Protocol& gameData, std::string_view engineProtocolVersion,
                                         const std::filesystem::path& gameDirectory)
{
    versionText = engineProtocolVersion;
    gameDataName = gameData.name;
    vehicleSkinCount = static_cast<std::int32_t>(gameData.workshop.skinCount);
    gameDirectoryText = gameDirectory.wstring();
    layouts = gameData.layouts;

    const Protocol::LuaApi& source = gameData.lua;
    lua = EngineProtocolLuaApi{
        static_cast<void**>(Address(source.stateVariable)),
        Address(source.getTop),
        Address(source.setTop),
        Address(source.remove),
        Address(source.insert),
        Address(source.pushValue),
        Address(source.type),
        Address(source.isNumber),
        Address(source.toNumber),
        Address(source.toBoolean),
        Address(source.toString),
        Address(source.toUserData),
        Address(source.pushNil),
        Address(source.pushNumber),
        Address(source.pushLengthString),
        Address(source.pushClosure),
        Address(source.pushBoolean),
        Address(source.getTable),
        Address(source.rawGet),
        Address(source.rawGetInteger),
        Address(source.newTable),
        Address(source.setTable),
        Address(source.rawSet),
        Address(source.rawSetInteger),
        Address(source.protectedCall),
    };

    api.size = sizeof(EngineProtocolApi);
    api.versionMajor = ENGINE_PROTOCOL_API_VERSION_MAJOR;
    api.versionMinor = ENGINE_PROTOCOL_API_VERSION_MINOR;
    api.engineProtocolVersion = versionText.c_str();
    api.gameDataName = gameDataName.c_str();
    api.gameDirectory = gameDirectoryText.c_str();
    api.layouts = &layouts;
    api.engineTypesHash = EngineTypes::layoutHash;
    api.lua = &lua;
    api.GetExtensionName = &GetExtensionName;
    api.GetExtensionDataDirectory = &GetExtensionDataDirectory;
    api.AddListener = &AddListener;
    api.RemoveListener = &RemoveListener;
    api.SetListenerEnabled = &SetListenerEnabled;
    api.ClaimTool = &ClaimTool;
    api.ReleaseTool = &ReleaseTool;
    api.FindObject = &FindObject;
    api.GetPrototypeClass = &GetPrototypeClass;
    api.GetPrototype = &GetPrototype;
    api.GetUiWindow = &GetUiWindow;
    api.GetUiWindowId = &GetUiWindowId;
    api.CreateUiWindow = &CreateUiWindow;
    api.AddUiWindow = &AddUiWindow;
    api.SetUiWindowVisible = &SetUiWindowVisible;
    api.AddUiChildWindow = &AddUiChildWindow;
    api.AddUiListBoxItem = &AddUiListBoxItem;
    api.ClearUiListBox = &ClearUiListBox;
    api.LoadLevel = &LoadLevel;
    api.MoveUiChildWindowToFront = &MoveUiChildWindowToFront;
    api.RedirectGameFile = &RedirectGameFile;
    api.SetVehicleHeadlights = &SetVehicleHeadlights;
    api.SetVehicleHorn = &SetVehicleHorn;
    api.GetGameTime = &GetGameTime;
    api.SetGameTime = &SetGameTime;
    api.GetWeather = &GetWeather;
    api.GetWeatherCount = &GetWeatherCount;
    api.SetWeather = &SetWeather;
    api.GetProfileName = &GetProfileName;
    api.SetObjectFullName = &SetObjectFullName;
    api.QuitToMainMenu = &QuitToMainMenu;
    api.GetObjectIds = &GetObjectIds;
    api.SetCameraVehicle = &SetCameraVehicle;
    api.SetPauseAllowed = &SetPauseAllowed;
    api.SetBreakableObjectState = &SetBreakableObjectState;
    api.ApplyTestPatch = &ApplyTestPatch;
    api.ReleaseSingleInstanceMutex = &ReleaseSingleInstanceMutex;
    api.GetCursorObjectId = &GetCursorObjectId;
    api.SetTargetInfoObject = &SetTargetInfoObject;
    api.ClearTargetInfoObject = &ClearTargetInfoObject;
    api.SetPlayerVehicleStandIn = &SetPlayerVehicleStandIn;
    api.GetPlayerVehicleStandIn = &GetPlayerVehicleStandIn;
    api.GetOwnPlayerVehicleId = &GetOwnPlayerVehicleId;
    api.SetGameplayInputEnabled = &SetGameplayInputEnabled;
    api.IsGameplayInputEnabled = &IsGameplayInputEnabled;
    api.SetTownGateState = &SetTownGateState;
    api.SetTownLetsPlayerIn = &SetTownLetsPlayerIn;
    api.SetTownRuined = &SetTownRuined;
    api.SetVehiclePhysicsAnchor = &SetVehiclePhysicsAnchor;
    api.TakeFromChests = &TakeFromChests;
    api.OpenInventoryWindow = &OpenInventoryWindow;
    api.CanTownLetVehicleIn = &CanTownLetVehicleIn;
    api.LetVehicleIntoTown = &LetVehicleIntoTown;
    api.GetTownArticles = &GetTownArticles;
    api.SetTownArticle = &SetTownArticle;
    api.SetSettingsPage = &SetSettingsPage;
    api.AddSetting = &AddSetting;
    api.GetSettingValue = &GetSettingValue;
    api.SetSettingValue = &SetSettingValue;
    api.GetTownWarePrice = &GetTownWarePrice;
    api.GetWorkshopServicePrice = &GetWorkshopServicePrice;
    api.GetVehiclePartHealth = &GetVehiclePartHealth;
    api.SetVehiclePartHealth = &SetVehiclePartHealth;
    api.SetWorkshopSkin = &SetWorkshopSkin;
    api.GetWorkshopItemPrice = &GetWorkshopItemPrice;
    api.GetVehiclePart = &GetVehiclePart;
    api.GetItemCondition = &GetItemCondition;
    api.GetDayTime = &GetDayTime;
    api.SetDayTime = &SetDayTime;
    api.GetRelationship = &GetRelationship;
    api.GetGunFullShellsInPool = &GetGunFullShellsInPool;
    api.WatchPhysicsObject = &WatchPhysicsObject;
    api.LoseVehiclePart = &LoseVehiclePart;
    api.GetVehicleBrokenWheels = &GetVehicleBrokenWheels;
    api.BreakVehicleWheel = &BreakVehicleWheel;
    api.SetPhysicsObjectPosition = &SetPhysicsObjectPosition;
    api.IsInterfaceObject = &IsInterfaceObject;
    api.GetQuestStates = &GetQuestStates;
    api.SetQuestState = &SetQuestState;
    api.GetQuestItems = &GetQuestItems;
    api.ChangeQuestItem = &ChangeQuestItem;
    api.GetTriggerVariables = &GetTriggerVariables;
    api.ReloadGun = &ReloadGun;
    api.GetTownStorage = &GetTownStorage;
    api.PutIntoTownStorage = &PutIntoTownStorage;
    api.RemoveRepositoryObject = &RemoveRepositoryObject;
    api.SetTownStoragesFilledByGame = &SetTownStoragesFilledByGame;
    api.GetObjectAffixes = &GetObjectAffixes;
    api.ApplyObjectAffix = &ApplyObjectAffix;
    api.SetItemCondition = &SetItemCondition;
    api.FindFreePlace = &FindFreePlace;
    api.HasPlayerVehicleName = &HasPlayerVehicleName;
    api.GetVehiclePartGroups = &GetVehiclePartGroups;
    api.SetVehiclePartGroups = &SetVehiclePartGroups;
    api.GetSideRange = &GetSideRange;
    api.GetTolerance = &GetTolerance;
    api.SetTolerance = &SetTolerance;
    api.SetVehicleAngersSides = &SetVehicleAngersSides;
    api.TalkWithNpc = &TalkWithNpc;
    api.RunNpcScript = &RunNpcScript;
    api.PickDialogReply = &PickDialogReply;
    api.ExchangeVehiclePart = &ExchangeVehiclePart;
    api.GetDynamicQuests = &GetDynamicQuests;
    api.GetDynamicQuest = &GetDynamicQuest;
    api.CreateDynamicQuest = &CreateDynamicQuest;
    api.SetDynamicQuestStatus = &SetDynamicQuestStatus;
    api.SetDynamicQuestVehicles = &SetDynamicQuestVehicles;
    api.ExchangeVehicle = &ExchangeVehicle;
    api.ShowQuestInLog = &ShowQuestInLog;
    api.BuyVehicleSlotPart = &BuyVehicleSlotPart;
    api.SellVehicleSlotPart = &SellVehicleSlotPart;
    api.ReplayVehiclePartHit = &ReplayVehiclePartHit;
    api.OpenVehicleGround = &OpenVehicleGround;
    api.CloseVehicleGround = &CloseVehicleGround;
    api.MoveRepositoryItems = &MoveRepositoryItems;
    api.TakeVehicleSlotPart = &TakeVehicleSlotPart;
    api.PutVehicleSlotPart = &PutVehicleSlotPart;
    api.PickDialogJobReply = &PickDialogJobReply;
    api.SellTownItem = &SellTownItem;
    api.SellTownWares = &SellTownWares;
    api.MoveRepositoryObject = &MoveRepositoryObject;
    api.SetVehicleFuel = &SetVehicleFuel;
    api.GetTownObjectPrice = &GetTownObjectPrice;
    api.AddExtensionTexts = &AddExtensionTexts;
    api.GetText = &GetText;
    api.GetGameLanguage = &GetGameLanguage;
    api.ExchangeVehiclePartMoving = &ExchangeVehiclePartMoving;
    api.MoveVehicleSlotPart = &MoveVehicleSlotPart;
    api.SkipCinematic = &SkipCinematic;
    api.SetVehicleHidden = &SetVehicleHidden;
    api.GetInventoryWindowVehicleId = &GetInventoryWindowVehicleId;
    api.IsDraggingItem = &IsDraggingItem;
    api.FillInventoryWindow = &FillInventoryWindow;
    api.MakeTradeVehicle = &MakeTradeVehicle;
    api.DeleteTradeVehicle = &DeleteTradeVehicle;
    api.ExchangeVehiclePartWith = &ExchangeVehiclePartWith;
    api.IsRemovingObjects = &IsRemovingObjects;
    api.IsPlayerVehicleCopy = &IsPlayerVehicleCopy;
    api.SetPlayerActionsBlocked = &SetPlayerActionsBlocked;
    api.GetPlayerActionsBlocked = &GetPlayerActionsBlocked;
    api.IsNpcTalkWindowShown = &IsNpcTalkWindowShown;
    api.GetNpcTalkWindow = &GetNpcTalkWindow;
    api.GetDialogWindow = &GetDialogWindow;
    api.HighlightDialogReply = &HighlightDialogReply;
    api.GetDialogReplyColor = &GetDialogReplyColor;
    api.LeaveTownFromWindow = &LeaveTownFromWindow;
    api.DriveVehicleOnTownPath = &DriveVehicleOnTownPath;
    api.SetVehicleGhost = &SetVehicleGhost;
    api.RemoveVehicleGhostWhenPossible = &RemoveVehicleGhostWhenPossible;
    api.ShowTownWindow = &ShowTownWindow;
    api.PlaceVehicleAtTownPathEnd = &PlaceVehicleAtTownPathEnd;
    api.BurnVehicleFuel = &BurnVehicleFuel;
    api.GetObjectShownName = &GetObjectShownName;
    api.SetVehicleRamsAsPlayer = &SetVehicleRamsAsPlayer;
    api.PlayInterfaceSound = &PlayInterfaceSound;
    api.GetKeyboardWindow = &GetKeyboardWindow;
    api.GetDynamicQuestHuntTime = &GetDynamicQuestHuntTime;
    api.SetDynamicQuestHuntTime = &SetDynamicQuestHuntTime;
    api.SetHeadless = &SetHeadless;
    api.LoadSavedGame = &LoadSavedGame;
    api.SelectUiComboBoxData = &SelectUiComboBoxData;
    api.QuitGame = &QuitGame;
    api.SaveGame = &SaveGame;
    api.ShowLoadWindow = &ShowLoadWindow;
    api.SetLevelHeld = &SetLevelHeld;
    api.GetUiComboBoxSelectedData = &GetUiComboBoxSelectedData;
    api.IsInObjectModelBox = &IsInObjectModelBox;
    api.GetViewProjection = &GetViewProjection;
    api.RefreshSaveList = &RefreshSaveList;
    api.RepairPlayerTruckInWorkshop = &RepairPlayerTruckInWorkshop;
    api.AddExtensionTextFolder = &AddExtensionTextFolder;
    api.ServePlayerTruckInWorkshop = &ServePlayerTruckInWorkshop;
    api.InjectKeyboardInput = &InjectKeyboardInput;
    api.InjectMouseInput = &InjectMouseInput;
    api.RestoreObjectAsSold = &RestoreObjectAsSold;
    api.SaveObjectXml = &SaveObjectXml;
    api.LoadObjectXml = &LoadObjectXml;
    api.GetDialogReply = &GetDialogReply;
    api.RunDialogReplyResult = &RunDialogReplyResult;
    api.OpenTradeWindow = &OpenTradeWindow;
    api.GetTradeWindowPrice = &GetTradeWindowPrice;
    api.CloseTradeWindow = &CloseTradeWindow;
    api.DealInTradeWindow = &DealInTradeWindow;
    api.SetVehicleSlotPart = &SetVehicleSlotPart;
    api.IsDynamicDialogReply = &IsDynamicDialogReply;
    api.FireVehicleGun = &FireVehicleGun;
    api.RemoveRepositoryItems = &RemoveRepositoryItems;
    api.ShowVehicle = &ShowVehicle;
    api.MeasureUiText = &MeasureUiText;
    api.AddRepositoryObject = &AddRepositoryObject;
    api.GetDialogHello = &GetDialogHello;
    api.GetDialogAnswer = &GetDialogAnswer;
    api.GetDialogReplies = &GetDialogReplies;
    api.GetDialogJobLine = &GetDialogJobLine;
    api.SetDialogSelection = &SetDialogSelection;
    api.RunDialogReplyResultEffects = &RunDialogReplyResultEffects;
    api.ShowNpcTalk = &ShowNpcTalk;
    api.GetPhysicsObjectPosition = &GetPhysicsObjectPosition;
    api.TownWouldLetVehicleIn = &TownWouldLetVehicleIn;
    api.GetMotherPanelPage = &GetMotherPanelPage;
    api.ShowMotherPanelPage = &ShowMotherPanelPage;
    api.RefreshNearbyTownIcon = &RefreshNearbyTownIcon;
    api.SetPlayerHandBrakeHeld = &SetPlayerHandBrakeHeld;
    api.GetUiScreenSize = &GetUiScreenSize;
    api.GetVehicleSkinCount = &GetVehicleSkinCount;
    api.ReleaseCommunityPatchMemoryLog = &ReleaseCommunityPatchMemoryLog;
    api.SetVehicleGodMode = &SetVehicleGodMode;
    api.SetNpcTalkButtonEnabled = &SetNpcTalkButtonEnabled;
    api.SetVehicleHudColor = &SetVehicleHudColor;
    api.SetUserNavPoint = &SetUserNavPoint;
    api.ShowUiModelCharacter = &ShowUiModelCharacter;
    api.GetUiModelSkin = &GetUiModelSkin;
    api.GetUiModelSkinCount = &GetUiModelSkinCount;
    api.GetUiModelTextureSetCount = &GetUiModelTextureSetCount;
    api.SetUiButtonPressed = &SetUiButtonPressed;
    api.RenameProfile = &RenameProfile;
    api.ReturnPlayerToTown = &ReturnPlayerToTown;
    api.SetUiWindowPane = &SetUiWindowPane;
    api.ResetTownCameraMode = &ResetTownCameraMode;
    api.PutCameraAtTown = &PutCameraAtTown;
    api.SetUiWindowHideAnimationSkipped = &SetUiWindowHideAnimationSkipped;
    api.SetPlayerFuelBurn = &SetPlayerFuelBurn;
    api.GetLocationRadius = &GetLocationRadius;
    api.LocationContainsObject = &LocationContainsObject;
    api.SetRunWhileInactive = &SetRunWhileInactive;
    api.AutoSaveGame = &AutoSaveGame;
    api.GetItemInfoLineCount = &GetItemInfoLineCount;
    api.GetItemInfoLine = &GetItemInfoLine;
    api.SetItemInfoLineText = &SetItemInfoLineText;
    api.ShowItemInfoOfSlot = &ShowItemInfoOfSlot;
    api.PairItemInfoWindows = &PairItemInfoWindows;
    api.SetItemSlotHighlightPane = &SetItemSlotHighlightPane;
    api.SaveNewGame = &SaveNewGame;
    api.DeleteSavedGame = &DeleteSavedGame;
    api.AddVehicleObject = &AddVehicleObject;
    api.SetVehicleAiIgnored = &SetVehicleAiIgnored;
    api.FillVehicleGround = &FillVehicleGround;
    api.IsTownLeaveAsked = &IsTownLeaveAsked;
    api.SetTownLeaveAsked = &SetTownLeaveAsked;
    api.GetCinematicLine = &GetCinematicLine;
    api.SetScriptPausing = &SetScriptPausing;
    api.ResumeScript = &ResumeScript;
    api.DropScript = &DropScript;
    api.ReplaceRepositoryObject = &ReplaceRepositoryObject;
    api.DeleteRemovedObjects = &DeleteRemovedObjects;
    api.GetOverflowChestPrototype = &GetOverflowChestPrototype;
    api.GetGameFileRedirect = &GetGameFileRedirect;
    api.RefreshInventoryTruckWindows = &RefreshInventoryTruckWindows;
    api.IsTownOriginalObject = &IsTownOriginalObject;
    api.ReplaceTownOriginalObject = &ReplaceTownOriginalObject;
    api.RefreshRepositoryViews = &RefreshRepositoryViews;
    api.ForgetObjectChest = &ForgetObjectChest;
    api.GetVehicleGadgets = &GetVehicleGadgets;
    api.TakeVehicleGadget = &TakeVehicleGadget;
    api.PutVehicleGadget = &PutVehicleGadget;
    api.SetCrashFilesSuffix = &SetCrashFilesSuffix;
    api.SetCellsOnScreen = &SetCellsOnScreen;
    api.ReplayBossDamage = &ReplayBossDamage;
    api.PlayBossAction = &PlayBossAction;
    api.ExplodeBossLoad = &ExplodeBossLoad;
    api.TurnBossArm = &TurnBossArm;
    api.GetBossProgress = &GetBossProgress;
    api.SetBossProgress = &SetBossProgress;
    api.SetObjectDead = &SetObjectDead;
    api.HoldBossLoad = &HoldBossLoad;
    api.RunVehicleContact = &RunVehicleContact;
    api.ApplyVehicleGadgetsToPart = &ApplyVehicleGadgetsToPart;
    api.LoadSavedObjectXml = &LoadSavedObjectXml;
    api.SetCinematicLineSkip = &SetCinematicLineSkip;
    api.SetCinematicEndHeld = &SetCinematicEndHeld;
    api.SetDynamicQuestLogicDisabled = &SetDynamicQuestLogicDisabled;
    api.FailDynamicQuest = &FailDynamicQuest;
    api.SetConvoyTeamKept = &SetConvoyTeamKept;
    api.GetVehicleUnstuck = &GetVehicleUnstuck;
    api.UpdateShownLevelMap = &UpdateShownLevelMap;
    api.SetPhysicsObjectSolid = &SetPhysicsObjectSolid;
    api.SendObjectDeadNotice = &SendObjectDeadNotice;
    api.GetTownPrices = &GetTownPrices;
    api.SetTownPrices = &SetTownPrices;
    api.TakeFromChestsTaken = &TakeFromChestsTaken;
    api.ShowItemPickupMessage = &ShowItemPickupMessage;
    api.ShowItemsLeftMessage = &ShowItemsLeftMessage;
    api.SetMoveOutWatchers = &SetMoveOutWatchers;
    api.IsPrototypeAbstract = &IsPrototypeAbstract;
    api.PartFitsVehicleSlot = &PartFitsVehicleSlot;
    api.IsLockableTarget = &IsLockableTarget;
    api.GetRocketLockTimeout = &GetRocketLockTimeout;
    api.GetVehicleTopSpeed = &GetVehicleTopSpeed;
    api.CreateUiDigitalWindow = &CreateUiDigitalWindow;
    api.SetUiDigitalWindowNumber = &SetUiDigitalWindowNumber;
    api.SetUiDigitalWindowColor = &SetUiDigitalWindowColor;
    api.SetUiWindowBackImage = &SetUiWindowBackImage;
    api.PlayUiWindowAnimation = &PlayUiWindowAnimation;
    api.GetPrototypeParentName = &GetPrototypeParentName;
    api.GetPrototypeResourceTypeName = &GetPrototypeResourceTypeName;
    api.SaveJournalXml = &SaveJournalXml;
    api.LoadJournalXml = &LoadJournalXml;
    api.SetGunTargetObject = &SetGunTargetObject;
    api.SetNpcTalkButtonDisabledPane = &SetNpcTalkButtonDisabledPane;
    api.AddUiComboBoxItem = &AddUiComboBoxItem;
    api.ClearUiComboBox = &ClearUiComboBox;
    api.SelectUiComboBoxItem = &SelectUiComboBoxItem;
    api.GetUiComboBoxSelection = &GetUiComboBoxSelection;
    api.CreateUiModelWindow = &CreateUiModelWindow;
    api.RemoveUiChildWindow = &RemoveUiChildWindow;
    api.LoadAnimatedModels = &LoadAnimatedModels;
    api.IsAnimatedModelLoaded = &IsAnimatedModelLoaded;
    api.GetUiModelSkinParts = &GetUiModelSkinParts;
    api.SelectUiListBoxItem = &SelectUiListBoxItem;
    api.SetSoundVolumeScale = &SetSoundVolumeScale;
    api.SetProfile = &SetProfile;
    api.OpenMapCell = &OpenMapCell;
    api.GetMapCells = &GetMapCells;
    api.AddFadingMessageById = &AddFadingMessageById;
    api.SetStaticAutoGunControlled = &SetStaticAutoGunControlled;
    api.GetStaticAutoGunGun = &GetStaticAutoGunGun;
    api.PlacePhysicsObject = &PlacePhysicsObject;
    api.DamageStaticAutoGun = &DamageStaticAutoGun;
    api.FireGunShot = &FireGunShot;
    api.GetGunMuzzle = &GetGunMuzzle;
    api.GetGunMember = &GetGunMember;
    api.GetPhysicsObjectRotation = &GetPhysicsObjectRotation;
    return api;
}
