// TownHooks.cpp

#include "engine/TownHooks.h"
#include "truxx/engine/ui/Wnd.h"

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"
#include "truxx/game/uiWindows/MotherPanel.h"
#include "truxx/game/uiWindows/TownDlg.h"
#include "truxx/game/uiWindows/TownWindows/ConditionalClosing.h"
#include "truxx/game/uiWindows/TownWindows/ConditionalClosingNode.h"
#include "truxx/Server/GameEvent.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/Server/Relationship.h"
#include "truxx/Server/Objects/Path.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Location.h"
#include "truxx/Server/Objects/Player.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/game/CMiracle3d.h"
#include "truxx/engine/ui/Wnd.h"
#include "truxx/Server/Objects/Town.h"
#include "engine/ApplicationHooks.h"
#include "engine/UserInterface.h"
#include "extensions/EventDispatcher.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PhysicObjHooks.h"
#include "engine/PlayerVehicle.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "objects/EngineString.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <utility>
#include <vector>

namespace Engine
{
    bool TownHooks::InstallGate(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        return CodePatcher::Install(data.hooks.townOpenGate, &OpenGateHook, originalOpenGate, errorMessage) &&
               CodePatcher::Install(data.hooks.townCloseGate, &CloseGateHook, originalCloseGate, errorMessage);
    }

    bool TownHooks::InstallEntering(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.townOpenGateToPlayer, &OpenGateToPlayerHook,
                                    originalOpenGateToPlayer, errorMessage);
    }

    bool TownHooks::InstallEntered(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.townCinematicEnd, &CinematicEndHook, originalCinematicEnd,
                                    errorMessage);
    }

    bool TownHooks::InstallLeaving(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.townLeaveTown, &LeaveTownHook, originalLeaveTown,
                                    errorMessage);
    }

    bool TownHooks::InstallLeaveAsked(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (!CodePatcher::Install(hooks.uiLeaveTown, &UiLeaveTownHook, originalUiLeaveTown, errorMessage))
        {
            return false;
        }
        // the panel's refresh after the leave, panel in esi
        const CodePatcher::RegisterConvention panelConvention{{CodePatcher::Register::Esi}, 0};
        if (std::string refreshError; !CodePatcher::Install(hooks.motherPanelAfterLeave, panelConvention,
                                                            reinterpret_cast<const void*>(&PanelAfterLeaveHook),
                                                            originalPanelAfterLeave, refreshError))
        {
            Log::Write("town: a blocked leave still takes the town tabs off the panel: {}", refreshError);
        }
        return true;
    }

    bool TownHooks::LeaveFromWindow(bool quick)
    {
        const Protocol& data = Protocol::Get();
        const auto manager = UserInterface::GetManager();
        if (manager == 0)
        {
            Log::Write("town: no town window to leave");
            return false;
        }
        // the engine's own when nobody patched it
        const auto leave = originalUiLeaveTown != nullptr ? originalUiLeaveTown
                                                          : reinterpret_cast<UiLeaveTownFunction>(data.hooks.uiLeaveTown.address);
        leavingFromWindow = true;
        leftFromWindow = false;
        // The blocked leave's panel: shown (ShowTownWindow opened it again) it is closed as Lua
        // MotherPanel:LeaveTown closes it (force: the UI LeaveTown, then the panel's refresh takes the
        // town tabs off it, then it hides); hidden (the leave button hid it) it is left as a talk's
        // leave leaves it (0x0045DA85: its flags' bit 0 set, the UI LeaveTown, the refresh). Showing
        // it here would run its modal loop until the player closes it.
        const std::uintptr_t panel = std::exchange(heldPanel, 0);
        const int panelId = panel != 0 ? hta::Wnd::At(panel)->windowId : -1;
        hta::MotherPanel* const motherPanel =
            panelId >= 0 && UserInterface::GetWindow(panelId) == panel ? hta::MotherPanel::At(panel) : nullptr;
        if (motherPanel != nullptr && (motherPanel->flags & 1) != 0)
        {
            hta::MotherPanel::Close(motherPanel, 1, quick ? 1 : 0);
        }
        if (!leftFromWindow)
        {
            leave(manager, 0, quick ? 1 : 0);
            if (motherPanel != nullptr && originalPanelAfterLeave != 0)
            {
                // the bit only for the refresh: the panel stays hidden
                const std::uint32_t before = motherPanel->flags;
                motherPanel->flags = before | 1;
                reinterpret_cast<PanelAfterLeaveFunction>(originalPanelAfterLeave)(panel);
                motherPanel->flags = before;
            }
        }
        leavingFromWindow = false;
        return true;
    }

    namespace
    {
        // The town dialog when it is set up (the game's Lua functions of the list need it so), else 0.
        std::uintptr_t FindSetUpTownDialog()
        {
            const Protocol::TownDialog& data = Protocol::Get().townDialog;
            const std::uintptr_t dialog = UserInterface::GetWindow(static_cast<int>(data.windowId));
            if (dialog == 0 || (hta::Wnd::At(dialog)->flags & 1) == 0)
            {
                Log::Write("town dialog: not there or not set up");
                return 0;
            }
            return dialog;
        }

        // The list's entry of that town and level, 0 for none.
        std::uintptr_t FindConditionalClosing(std::uintptr_t dialog, const char* townName, const char* levelName)
        {
            const hta::ConditionalClosingNode* const head = hta::TownDlg::At(dialog)->conditionalClosings;
            if (head == nullptr)
            {
                return 0;
            }
            for (const hta::ConditionalClosingNode* node = head->next; node != nullptr && node != head; node = node->next)
            {
                const hta::ConditionalClosing* const entry = node->entry;
                if (entry != nullptr &&
                    std::strcmp(EngineString::GetText(reinterpret_cast<std::uintptr_t>(&entry->townName)), townName) == 0 &&
                    std::strcmp(EngineString::GetText(reinterpret_cast<std::uintptr_t>(&entry->levelName)), levelName) == 0)
                {
                    return reinterpret_cast<std::uintptr_t>(entry);
                }
            }
            return 0;
        }
    }

    std::optional<bool> TownHooks::IsLeaveAsked(const char* townName, const char* levelName)
    {
        const std::uintptr_t dialog = townName != nullptr && levelName != nullptr ? FindSetUpTownDialog() : 0;
        if (dialog == 0)
        {
            return std::nullopt;
        }
        return FindConditionalClosing(dialog, townName, levelName) != 0;
    }

    bool TownHooks::SetLeaveAsked(const char* townName, const char* levelName, bool asked)
    {
        const std::uintptr_t dialog = townName != nullptr && levelName != nullptr ? FindSetUpTownDialog() : 0;
        if (dialog == 0)
        {
            return false;
        }
        if ((FindConditionalClosing(dialog, townName, levelName) != 0) == asked)
        {
            return true;
        }
        const EngineStringArgument town{townName};
        const EngineStringArgument level{levelName};
        if (asked)
        {
            hta::TownDlg::AddConditionalClosing(hta::TownDlg::At(dialog), reinterpret_cast<const hta::String*>(&town), reinterpret_cast<const hta::String*>(&level));
        }
        else
        {
            hta::TownDlg::RemoveConditionalClosing(hta::TownDlg::At(dialog), reinterpret_cast<const hta::String*>(&town), reinterpret_cast<const hta::String*>(&level));
        }
        return (FindConditionalClosing(dialog, townName, levelName) != 0) == asked;
    }

    bool TownHooks::ShowWindow(std::uintptr_t town)
    {
        if (!IsTown(town))
        {
            Log::Write("town: no town to show the window of");
            return false;
        }
        return ApplicationHooks::PostTownWindow(EngineObject::At(town)->GetId());
    }

    // OnCinematicEnd takes the entry's branch while vehicles-on-path is above 0. The original directly: no truck
    // entered, so no TownEnteredEvent. Its own count goes back to what it was.
    bool TownHooks::ReturnPlayer(std::uintptr_t town)
    {
        const Protocol& protocol = Protocol::Get();
        const CinematicEndFunction function =
            originalCinematicEnd != nullptr ? originalCinematicEnd : reinterpret_cast<CinematicEndFunction>(protocol.hooks.townCinematicEnd.address);
        if (!IsTown(town) || function == nullptr)
        {
            Log::Write("town: no town to return the player to, or not in this game build");
            return false;
        }
        // a game event as far as the hook reads it
        alignas(4) std::byte event[0x40]{};
        static_assert(sizeof(hta::GameEvent) <= sizeof(event));
        const auto eventAddress = reinterpret_cast<std::uintptr_t>(event);
        hta::GameEvent::At(eventAddress)->objectId = EngineObject::At(town)->GetId();
        hta::Town& game = *hta::Town::At(town);
        const std::int32_t before = game.vehiclesOnPath;
        game.vehiclesOnPath = 1;
        function(town, 0, eventAddress);
        game.vehiclesOnPath = before;
        return true;
    }

    // The camera steps of the entry's end (town-cinematic-end). That function cannot run for them alone: it
    // also posts the town's window, which would close a talk shown in the panel.
    bool TownHooks::PutCameraAtTown(std::uintptr_t town)
    {
        using LookAtFunction = void(__fastcall*)(std::uintptr_t view, std::uintptr_t unused, const float* point);
        const Protocol& protocol = Protocol::Get();
        const Protocol::Application& game = protocol.application;
        hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        if (!IsTown(town) || application == nullptr || game.cameraModeTown == 0 || game.cameraViewLookAt == 0)
        {
            Log::Write("town: the camera cannot be put at the town");
            return false;
        }
        alignas(16) float townPosition[4] = {};
        hta::PhysicObj::At(town)->GetPosition(townPosition);
        for (std::uint32_t axis = 0; axis < 3; ++axis)
        {
            application->cameraPosition[axis] = townPosition[axis] + hta::Town::At(town)->cameraOffset[axis];
        }
        // (a truck inside a town has no physics body: its position is where it was hidden)
        alignas(16) float truckPosition[4] = {};
        if (PhysicObjHooks::GetPosition(PlayerVehicle::GetId(), truckPosition))
        {
            reinterpret_cast<LookAtFunction>(game.cameraViewLookAt)(reinterpret_cast<std::uintptr_t>(&application->cameraView), 0,
                                                                    truckPosition);
        }
        application->cameraMode = static_cast<std::int32_t>(game.cameraModeTown);
        return true;
    }

    bool TownHooks::DriveOnPath(std::uintptr_t town, std::uintptr_t vehicle, bool entering)
    {
        if (!IsTown(town) || vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("town: no town or vehicle to drive on its path");
            return false;
        }
        // as open-gate-to-player / town-leave-town drive the player's truck, without their cinematic;
        // placed at once (as the exit places): the entry's later place (PlaceVehicleOnPath with 1)
        // is kept in the town until a cinematic starts there - without one of its own, the next
        // truck's would put this vehicle back at the entry path's start
        hta::Town& game = *hta::Town::At(town);
        hta::Path* const path = hta::Path::At(reinterpret_cast<std::uintptr_t>(entering ? &game.entryPath : &game.exitPath));
        if (path->pointsBegin == nullptr || path->pointsEnd == path->pointsBegin)
        {
            Log::Write("town {}: no {} path", EngineObject::At(town)->GetId(), entering ? "entry" : "exit");
            return false;
        }
        hta::Vehicle* const truck = hta::Vehicle::At(vehicle);
        game.PlaceVehicleOnPath(truck, path, false);
        if (entering)
        {
            truck->SetTownPathFlag(true);
        }
        truck->FollowPath(path);
        return true;
    }

    // As the game places a vehicle at a path's start (PlaceVehicleOnPath, at once): with a path of
    // two points - the town path's last point, then one as far beyond it as the point before it
    // lies behind - it stands at the end, turned the way the path ran into it.
    bool TownHooks::PlaceAtPathEnd(std::uintptr_t town, std::uintptr_t vehicle, bool entering)
    {
        if (!IsTown(town) || vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("town: no town or vehicle to place at its path's end");
            return false;
        }
        hta::Town& game = *hta::Town::At(town);
        const hta::Path& path = *hta::Path::At(reinterpret_cast<std::uintptr_t>(entering ? &game.entryPath : &game.exitPath));
        // its points' coordinates: x, z of each
        const auto* const first = reinterpret_cast<const float*>(path.pointsBegin);
        const auto* const end = reinterpret_cast<const float*>(path.pointsEnd);
        if (first == nullptr || end - first < 2)
        {
            Log::Write("town {}: no {} path", EngineObject::At(town)->GetId(), entering ? "entry" : "exit");
            return false;
        }
        const float lastX = end[-2];
        const float lastZ = end[-1];
        float stepX = 0.0f;
        float stepZ = 0.0f;
        if (end - first >= 4)
        {
            stepX = lastX - end[-4];
            stepZ = lastZ - end[-3];
        }
        float points[4] = {lastX, lastZ, lastX + stepX, lastZ + stepZ};
        // a path as far as PlaceVehicleOnPath reads it: its points
        alignas(4) std::byte endPath[sizeof(hta::Path)]{};
        hta::Path* const placed = hta::Path::At(reinterpret_cast<std::uintptr_t>(endPath));
        placed->pointsBegin = reinterpret_cast<std::byte*>(&points[0]);
        placed->pointsEnd = reinterpret_cast<std::byte*>(&points[4]);
        game.PlaceVehicleOnPath(hta::Vehicle::At(vehicle), placed, false);
        return true;
    }

    void __fastcall TownHooks::UiLeaveTownHook(std::uintptr_t manager, std::uintptr_t unused, std::uint32_t quick)
    {
        leaveBlocked = false;
        if (!leavingFromWindow && EventDispatcher::HasListeners(EngineProtocolEvent_TownLeaveAsked))
        {
            EngineProtocolTownLeaveAskedEvent asked{(quick & 0xFF) != 0 ? 1 : 0};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_TownLeaveAsked, &asked) == EngineProtocolEventResult_Block)
            {
                leaveBlocked = true;
                return;
            }
        }
        if (leavingFromWindow)
        {
            leftFromWindow = true;
        }
        originalUiLeaveTown(manager, unused, quick);
    }

    // Right after the UI LeaveTown: a blocked one left the town, so the panel keeps its town tabs
    // (the bar's, the leave's) - the leave that follows (LeaveFromWindow) closes this panel.
    void __stdcall TownHooks::PanelAfterLeaveHook(std::uintptr_t panel)
    {
        if (std::exchange(leaveBlocked, false))
        {
            heldPanel = panel;
            return;
        }
        reinterpret_cast<PanelAfterLeaveFunction>(originalPanelAfterLeave)(panel);
    }

    // not patched (nobody listens): the engine's own functions
    TownHooks::GateFunction TownHooks::GetOpenGate()
    {
        return originalOpenGate != nullptr ? originalOpenGate
                                           : reinterpret_cast<GateFunction>(Protocol::Get().hooks.townOpenGate.address);
    }

    TownHooks::GateFunction TownHooks::GetCloseGate()
    {
        return originalCloseGate != nullptr ? originalCloseGate
                                            : reinterpret_cast<GateFunction>(Protocol::Get().hooks.townCloseGate.address);
    }

    TownHooks::OpenGateToPlayerFunction TownHooks::GetOpenGateToPlayer()
    {
        return originalOpenGateToPlayer != nullptr
                   ? originalOpenGateToPlayer
                   : reinterpret_cast<OpenGateToPlayerFunction>(Protocol::Get().hooks.townOpenGateToPlayer.address);
    }

    bool TownHooks::IsTown(std::uintptr_t object)
    {
        return object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::Town);
    }

    // The towns' location handlers turn the icon on and off only for a player-controlled vehicle
    // that enters and leaves: one removed, replaced or taken over inside <town>_enter leaves it on.
    // Every town's icon is set here as its location contains the vehicle (the one on last).
    bool TownHooks::RefreshNearbyTownIcon(std::uintptr_t vehicle)
    {
        const Protocol::Town& functions = Protocol::Get().town;
        if (functions.nearbyTownMessage == 0)
        {
            return false;
        }
        const std::int32_t vehicleId = vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1;
        std::int32_t nearTownId = -1;
        for (const std::int32_t id : ObjContainerHooks::GetAllObjectIds())
        {
            const std::uintptr_t town = ObjContainerHooks::FindObject(id);
            if (!IsTown(town))
            {
                continue;
            }
            hta::Location* const location = hta::Town::At(town)->FindChildLocation(hta::Town::EnterLocationType);
            const std::int32_t townId = EngineObject::At(town)->GetId();
            if (location != nullptr && vehicleId >= 0 && location->ContainsObject(vehicleId))
            {
                nearTownId = townId;
                continue;
            }
            ApplicationHooks::PostNearbyTown(townId, false);
        }
        if (nearTownId >= 0)
        {
            ApplicationHooks::PostNearbyTown(nearTownId, true);
        }
        return true;
    }

    bool TownHooks::IsPathFree(std::uintptr_t town)
    {
        return hta::Town::At(town)->vehiclesOnPath <= 0;
    }

    bool TownHooks::SetGateState(std::uintptr_t town, std::int32_t state)
    {
        if (!IsTown(town) || hta::Town::At(town)->gateNode == nullptr)
        {
            return false;
        }
        switch (state)
        {
        case EngineProtocolTownGateState_Opening:
            GetOpenGate()(town, 0);
            return true;
        case EngineProtocolTownGateState_Closing:
            GetCloseGate()(town, 0);
            return true;
        case EngineProtocolTownGateState_Open:
        case EngineProtocolTownGateState_Closed:
            // as Town::Load and the end of the entry cinematic do it: the animation's last frame
            // of that state and the gate's collision (off only while open)
            hta::Town::At(town)->gateState = state;
            hta::Town::At(town)->ApplyGateState();
            return true;
        default:
            return false;
        }
    }

    bool TownHooks::SetLetsPlayerIn(std::uintptr_t town, bool letsIn)
    {
        if (!IsTown(town))
        {
            return false;
        }
        hta::Town::At(town)->SetOpenGateToPlayer(letsIn);
        return true;
    }

    bool TownHooks::SetRuined(std::uintptr_t town, bool ruined)
    {
        if (!IsTown(town))
        {
            return false;
        }
        hta::Town::At(town)->SetRuined(ruined);
        return true;
    }

    // In the order of Town::OnHorn (see [town] on-horn); the player-controlled check is left out
    // (a co-op puppet is not player-controlled), and so is the free path (open-gate-to-player's).
    // A town without a gate (r1m1's TheGloohoe) lets trucks in like one with a gate.
    // A refusal is logged with the check that failed.
    bool TownHooks::CanLetVehicleIn(std::uintptr_t town, std::uintptr_t vehicle)
    {
        if (!IsTown(town) || vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            return false;
        }
        const std::string refusal = FindEntryRefusal(town, vehicle);
        if (refusal.empty())
        {
            return true;
        }
        Log::Write("town '{}' does not let vehicle {} in: {}", EngineObject::At(town)->GetName(),
                   EngineObject::At(vehicle)->GetId(), refusal);
        return false;
    }

    bool TownHooks::WouldLetVehicleIn(std::uintptr_t town, std::uintptr_t vehicle)
    {
        if (!IsTown(town) || vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            return false;
        }
        const std::string refusal = FindEntryRefusal(town, vehicle, false);
        if (refusal.empty())
        {
            return true;
        }
        Log::Write("town '{}' would not let vehicle {} in: {}", EngineObject::At(town)->GetName(),
                   EngineObject::At(vehicle)->GetId(), refusal);
        return false;
    }

    // Empty: the town lets the vehicle in; otherwise the first of the horn's checks that fails
    // (checkPlace false: all but the vehicle's place in the entry location).
    std::string TownHooks::FindEntryRefusal(std::uintptr_t town, std::uintptr_t vehicle, bool checkPlace)
    {
        hta::Location* const location = hta::Town::At(town)->FindChildLocation(hta::Town::EnterLocationType);
        if (location == nullptr)
        {
            return "the town has no entry location";
        }
        const std::int32_t flags = hta::Obj::At(vehicle)->flags;
        if ((flags & hta::Town::HornBlockingObjectFlags) != 0)
        {
            return std::format("the vehicle's flags 0x{:X} have 0x{:X}", flags, hta::Town::HornBlockingObjectFlags);
        }
        // [town] object-horn-blocker is the parent repository's getter
        if (const void* const parentRepository = hta::Obj::At(vehicle)->parentRepository; parentRepository != nullptr)
        {
            return std::format("the vehicle is in a repository ({})", parentRepository);
        }
        const std::int32_t vehicleId = EngineObject::At(vehicle)->GetId();
        if (checkPlace && !location->ContainsObject(vehicleId))
        {
            return std::format("the vehicle is not in its entry location '{}'", EngineObject::At(location->Address())->GetName());
        }
        if (hta::Town::At(town)->letsPlayerIn == 0)
        {
            return "the town does not let the player in";
        }
        const std::int32_t vehicleBelong = hta::Obj::At(vehicle)->belong;
        const std::int32_t townBelong = hta::Obj::At(town)->belong;
        const std::int32_t relationship = GetRelationship(vehicleBelong, townBelong);
        if (relationship == 0)
        {
            return "no relationship manager";
        }
        if (relationship <= 1)
        {
            return std::format("relationship {} of belong {} to the town's {} (more than 1 needed)", relationship,
                               vehicleBelong, townBelong);
        }
        return {};
    }

    std::int32_t TownHooks::GetRelationship(std::int32_t belong1, std::int32_t belong2)
    {
        hta::Relationship* const relationships = hta::Relationship::Instance();
        return relationships != nullptr ? relationships->GetRelationship(belong1, belong2) : 0;
    }

    bool TownHooks::LetVehicleIn(std::uintptr_t town, std::uintptr_t vehicle)
    {
        if (!IsTown(town) || vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ||
            !IsPathFree(town))
        {
            return false;
        }
        OpenGateToPlayer(GetOpenGateToPlayer(), town, vehicle);
        return true;
    }

    // A town without an entry path (r1m1's TheGloohoe) opens its window at once, with no
    // cinematic and so no on-cinematic-end: vehicles-on-path goes to 1, not 2. The vehicle is
    // inside then, and TownEnteredEvent is raised for it here.
    void TownHooks::OpenGateToPlayer(OpenGateToPlayerFunction function, std::uintptr_t town, std::uintptr_t vehicle)
    {
        const hta::Town& game = *hta::Town::At(town);
        const std::int32_t before = game.vehiclesOnPath;
        function(town, 0, vehicle);
        if (before <= 0 && game.vehiclesOnPath == 1 && vehicle != 0 &&
            EventDispatcher::HasListeners(EngineProtocolEvent_TownEntered))
        {
            EngineProtocolTownEnteredEvent entered{EngineObject::At(town)->GetId(), reinterpret_cast<void*>(town),
                                                   EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle)};
            EventDispatcher::Dispatch(EngineProtocolEvent_TownEntered, &entered);
        }
    }

    // True: the change goes on. Raised only when OpenGate / CloseGate would change the gate.
    bool TownHooks::RaiseGate(std::uintptr_t town, std::int32_t state)
    {
        if (hta::Town::At(town)->gateNode == nullptr ||
            !EventDispatcher::HasListeners(EngineProtocolEvent_TownGate))
        {
            return true;
        }
        const auto previousState = hta::Town::At(town)->gateState;
        const bool unchanged =
            state == EngineProtocolTownGateState_Opening
                ? previousState == EngineProtocolTownGateState_Opening || previousState == EngineProtocolTownGateState_Open
                : previousState == EngineProtocolTownGateState_Closing ||
                      previousState == EngineProtocolTownGateState_Closed;
        if (unchanged)
        {
            return true;
        }
        EngineProtocolTownGateEvent event{EngineObject::At(town)->GetId(), reinterpret_cast<void*>(town), state,
                                          previousState};
        return EventDispatcher::Dispatch(EngineProtocolEvent_TownGate, &event) != EngineProtocolEventResult_Block;
    }

    void __fastcall TownHooks::OpenGateHook(std::uintptr_t town, std::uintptr_t unused)
    {
        if (RaiseGate(town, EngineProtocolTownGateState_Opening))
        {
            originalOpenGate(town, unused);
        }
    }

    void __fastcall TownHooks::CloseGateHook(std::uintptr_t town, std::uintptr_t unused)
    {
        if (RaiseGate(town, EngineProtocolTownGateState_Closing))
        {
            originalCloseGate(town, unused);
        }
    }

    // The engine does nothing while a vehicle is on the town's path; the event is raised only when it acts.
    void __fastcall TownHooks::OpenGateToPlayerHook(std::uintptr_t town, std::uintptr_t, std::uintptr_t vehicle)
    {
        if (IsPathFree(town) && vehicle != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_TownEntering))
        {
            EngineProtocolTownEnteringEvent event{EngineObject::At(town)->GetId(), reinterpret_cast<void*>(town),
                                                  EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_TownEntering, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        OpenGateToPlayer(originalOpenGateToPlayer, town, vehicle);
    }

    // The handler counts the entering truck down (vehicles-on-path) for an entry and for the end
    // of the exit cinematic alike; only an entry had it above 0 (2 from open-gate-to-player).
    std::int32_t __fastcall TownHooks::CinematicEndHook(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t event)
    {
        const hta::Town& game = *hta::Town::At(town);
        const std::int32_t before = game.vehiclesOnPath;
        const std::int32_t result = originalCinematicEnd(town, unused, event);
        if (before > 0 && game.vehiclesOnPath == before - 1 &&
            EventDispatcher::HasListeners(EngineProtocolEvent_TownEntered))
        {
            // the truck the handler took: the player's (as the game sees it, a stand-in too)
            const hta::Player* const player = hta::Player::Instance();
            const std::int32_t vehicleId = player != nullptr ? player->vehicleId : -1;
            const std::uintptr_t vehicle = vehicleId >= 0 ? ObjContainerHooks::FindObject(vehicleId) : 0;
            EngineProtocolTownEnteredEvent entered{EngineObject::At(town)->GetId(), reinterpret_cast<void*>(town),
                                                   vehicle != 0 ? vehicleId : -1, reinterpret_cast<void*>(vehicle)};
            EventDispatcher::Dispatch(EngineProtocolEvent_TownEntered, &entered);
        }
        return result;
    }

    void __fastcall TownHooks::LeaveTownHook(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t vehicle,
                                        std::uint32_t quick)
    {
        if (vehicle != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_TownLeaving))
        {
            EngineProtocolTownLeavingEvent leaving{EngineObject::At(town)->GetId(), reinterpret_cast<void*>(town),
                                                   EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                   (quick & 0xFF) != 0 ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_TownLeaving, &leaving);
        }
        originalLeaveTown(town, unused, vehicle, quick);
    }
}
