// TownHooks.h
//
// The towns of the level (class Town, data gameobjects\towns.xml). A town lets the player's truck
// in through its gate: the player honks inside its <name>_enter location, the town checks the
// truck (OnHorn) and lets it in (Town::OpenGateToPlayer): it opens the gate (Town::OpenGate) and
// drives the truck in under a cinematic, then closes the gate behind it (Town::CloseGate). The
// gate blocks in every state but open. The entry cinematic's end puts the gate fully open and
// opens the town's window; leaving (Town::LeaveTown) drives the truck out along the exit path,
// and the gate closes when it reaches the path's end. Everything happens in one game only.
// OpenGate / CloseGate are patched to raise TownGateEvent for a change and OpenGateToPlayer to
// raise TownEnteringEvent (a listener may block either); the cinematic's end raises
// TownEnteredEvent after an entry and LeaveTown TownLeavingEvent. These set a town as its own
// functions do, without the events.

#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace Engine
{
    class TownHooks
    {
    public:
        TownHooks() = delete;

        static bool InstallGate(std::string& errorMessage);
        static bool InstallEntering(std::string& errorMessage);
        static bool InstallEntered(std::string& errorMessage);
        static bool InstallLeaving(std::string& errorMessage);
        static bool InstallLeaveAsked(std::string& errorMessage);  // TownLeaveAskedEvent
        // The town window's leave as its button does, without TownLeaveAskedEvent.
        static bool LeaveFromWindow(bool quick);
        // The town's window opened as an entry's end opens it (posted: shown in the next frames).
        static bool ShowWindow(std::uintptr_t town);
        // The end of the player's entry again, its truck already inside: see EngineTown::ReturnPlayer.
        static bool ReturnPlayer(std::uintptr_t town);
        // Only the camera of ReturnPlayer: at the town, in the town's mode, turned at the truck.
        static bool PutCameraAtTown(std::uintptr_t town);
        // The vehicle on the town's entry or exit path, driven along it (no cinematic, no gate).
        static bool DriveOnPath(std::uintptr_t town, std::uintptr_t vehicle, bool entering);
        // The vehicle at the end of the town's entry or exit path, turned along its last stretch,
        // standing: where the drive ends.
        static bool PlaceAtPathEnd(std::uintptr_t town, std::uintptr_t vehicle, bool entering);
        // Whether the leave of that town of that level asks the level's scripts (the town dialog's list, Lua
        // SetConditionalClosingForTown); nothing when the dialog is not there or not set up (logged).
        static std::optional<bool> IsLeaveAsked(const char* townName, const char* levelName);
        // ... set or cleared as SetConditionalClosingForTown does. False when it cannot (logged).
        static bool SetLeaveAsked(const char* townName, const char* levelName, bool asked);

        // EngineProtocolTownGateState: Opening / Closing through OpenGate / CloseGate (the
        // animation), Open / Closed at once (the state written, then ApplyGateState as after a
        // load). False when the object is not a town, has no gate, or for another state.
        static bool SetGateState(std::uintptr_t town, std::int32_t state);

        // Town::SetOpenGateToPlayer / SetRuined (what Lua's town methods call); false when the
        // object is not a town.
        static bool SetLetsPlayerIn(std::uintptr_t town, bool letsIn);
        static bool SetRuined(std::uintptr_t town, bool ruined);

        // The horn's checks (Town::OnHorn) for this vehicle but the player-controlled one (not the
        // free path: LetVehicleIn needs it). A refusal is logged with the check that failed.
        static bool CanLetVehicleIn(std::uintptr_t town, std::uintptr_t vehicle);
        // The same checks but the vehicle's place (inside the town's <town>_enter): a vehicle that is
        // not at the horn's place, e.g. one that drove through an open gate behind another.
        static bool WouldLetVehicleIn(std::uintptr_t town, std::uintptr_t vehicle);
        // The HUD's horn icon as the vehicle (the player's) stands now: on for the town whose
        // <town>_enter contains it, off for every other town. False when this game build has no
        // such message.
        static bool RefreshNearbyTownIcon(std::uintptr_t vehicle);
        // Town::OpenGateToPlayer without TownEnteringEvent; false when the object is not a town,
        // the other not a vehicle, or a vehicle is on the town's path.
        static bool LetVehicleIn(std::uintptr_t town, std::uintptr_t vehicle);
        // The relationship manager's GetRelationship: what belong1's side thinks of belong2's
        // (1 enemy, 2 neutral, 3 ally, 4 the same belong); 0 when there is no relationship manager.
        static std::int32_t GetRelationship(std::int32_t belong1, std::int32_t belong2);

    private:
        static bool IsTown(std::uintptr_t object);
        static bool IsPathFree(std::uintptr_t town);
        static std::string FindEntryRefusal(std::uintptr_t town, std::uintptr_t vehicle, bool checkPlace = true);

        // void __thiscall OpenGate() / CloseGate()
        static void __fastcall OpenGateHook(std::uintptr_t town, std::uintptr_t unused);
        static void __fastcall CloseGateHook(std::uintptr_t town, std::uintptr_t unused);
        static bool RaiseGate(std::uintptr_t town, std::int32_t state);
        // void __thiscall OpenGateToPlayer(Vehicle* vehicle), ret 0x4
        static void __fastcall OpenGateToPlayerHook(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t vehicle);
        // int __thiscall OnCinematicEnd(const GameEvent* event), ret 0x4
        static std::int32_t __fastcall CinematicEndHook(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t event);
        // void __thiscall LeaveTown(Vehicle* vehicle, bool quick), ret 0x8
        static void __fastcall LeaveTownHook(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t vehicle,
                                             std::uint32_t quick);

        // void __thiscall (UI manager)::LeaveTown(bool quick), ret 0x4
        static void __fastcall UiLeaveTownHook(std::uintptr_t manager, std::uintptr_t unused, std::uint32_t quick);
        using UiLeaveTownFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, std::uint32_t quick);
        static inline UiLeaveTownFunction originalUiLeaveTown = nullptr;
        static inline bool leavingFromWindow = false;  // LeaveFromWindow runs the leave: not asked again
        static inline bool leftFromWindow = false;     // ... and the UI LeaveTown ran
        static inline bool leaveBlocked = false;       // the last UI LeaveTown was blocked
        // void (MotherPanel* panel in esi): the panel's refresh after the UI LeaveTown
        static void __stdcall PanelAfterLeaveHook(std::uintptr_t panel);
        using PanelAfterLeaveFunction = void(__stdcall*)(std::uintptr_t panel);
        static inline std::uintptr_t originalPanelAfterLeave = 0;
        static inline std::uintptr_t heldPanel = 0;  // the panel of the blocked leave (LeaveFromWindow closes it)

        using GateFunction = void(__fastcall*)(std::uintptr_t town, std::uintptr_t unused);
        using OpenGateToPlayerFunction = void(__fastcall*)(std::uintptr_t town, std::uintptr_t unused,
                                                           std::uintptr_t vehicle);
        using CinematicEndFunction = std::int32_t(__fastcall*)(std::uintptr_t town, std::uintptr_t unused,
                                                               std::uintptr_t event);
        using LeaveTownFunction = void(__fastcall*)(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t vehicle,
                                                    std::uint32_t quick);
        static GateFunction GetOpenGate();
        static GateFunction GetCloseGate();
        static OpenGateToPlayerFunction GetOpenGateToPlayer();
        // calls it, then raises TownEnteredEvent when a town without an entry path took the vehicle
        static void OpenGateToPlayer(OpenGateToPlayerFunction function, std::uintptr_t town, std::uintptr_t vehicle);

        static inline GateFunction originalOpenGate = nullptr;
        static inline GateFunction originalCloseGate = nullptr;
        static inline OpenGateToPlayerFunction originalOpenGateToPlayer = nullptr;
        static inline CinematicEndFunction originalCinematicEnd = nullptr;
        static inline LeaveTownFunction originalLeaveTown = nullptr;
    };
}
