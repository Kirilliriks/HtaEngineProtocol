// CinematicHooks.h
//
// The game's cinematics (the cinematic camera, application +cinematic; [cinematic]): a scene of the
// story started by a level's script (server.lua StartCinematic), or a town's entry / exit drive
// (Town::StartEntryCinematic). The player's skip key in a cinematic (Esc: IM_CINEMATIC_SKIP, only
// bound in GS_CINEMATIC) reaches the skip handler, which asks the cinematic to end; its end raises
// GE_SKIP_CINEMATIC (skipped) or GE_END_CINEMATIC (ended by itself) through the server, and the
// triggers waiting for them run.
//
// Patched when CinematicEvent gets its first listener: the camera's Play and FlyAround, the two ways a
// cinematic starts, raise the stage Started (when no path played before), the skip handler SkipAsked (a listener may block it: the cinematic
// goes on), the server's raise of those game events the stages Skipped / Ended (after the triggers
// ran), and StartEntryCinematic marks the cinematic as a town's until it ends (townCinematic).
// Skip skips as the key does, without SkipAsked.
//
// A story's cinematic holds a camera item while its panel shows a line, and the line skip key (IM_CINEMATIC_SKIP_MSG)
// ends a line at once, so that key shortens the cinematic in that game alone. SetLineSkip takes it away.
// SetEndHeld keeps the last camera item from ending: the camera stays at its path's end, as it does for a line,
// until the cinematic is skipped or the hold is released. CinematicEvent EndHeld tells when the cinematic has played
// all of it: the step would end that item then (its time up, no line queued or shown), the hold alone keeps it.
//
// Patched when ScriptCinematicEvent gets its first listener: the camera's Play and FlyAround, its Lua method
// StartCinematic, the Lua natives UpdateCinematic and ChangeMode and CinemaPanel:AddMessage raise it before they act,
// and a listener may block the call (a game that runs a script without playing its cinematic).

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class CinematicHooks
    {
    public:
        CinematicHooks() = delete;

        // CinematicEvent
        static bool Install(std::string& errorMessage);
        // ScriptCinematicEvent
        static bool InstallScriptCalls(std::string& errorMessage);

        // A cinematic line's record ([cinema-lines]): its time, seconds, and its voice's file (empty: none). False
        // when there is no such line (or this game build cannot tell; logged).
        static bool GetLine(std::int32_t lineId, float& time, std::string& voice);

        // The playing cinematic skipped as the skip key does (GE_SKIP_CINEMATIC follows in the next
        // frames); a town's only with townCinematicToo. False when none plays (or a town's is left)
        // or this game build has no skip handler (logged).
        static bool Skip(bool townCinematicToo);

        // False: the line skip key does nothing (the engine's handler is replaced); true: as the game has it.
        static bool SetLineSkip(bool enabled, std::string& errorMessage);
        // True: a story's cinematic does not end by itself. A skip still ends it. Game thread.
        static void SetEndHeld(bool held);
        // The step's own test after the wait ([cinematic] step): the playing item ends once its path's time left (none
        // playing: 0) is no more than its fade-out time and the cinema panel holds no line.
        static bool IsItemOver(std::uintptr_t cinematic);

    private:
        // int (const ImpulseEvent* event in eax, application in esi), plain ret
        static std::int32_t __stdcall SkipHook(std::uintptr_t event, std::uintptr_t application);
        // void __thiscall Server::RaiseGameEvent(int gameEvent), ret 0x4 (this unused)
        static void __fastcall RaiseGameEventHook(std::uintptr_t server, std::uintptr_t unused, std::int32_t gameEvent);
        // void __thiscall Town::StartEntryCinematic(Vehicle* vehicle, path& path), ret 0x8
        static void __fastcall StartEntryCinematicHook(std::uintptr_t town, std::uintptr_t unused,
                                                       std::uintptr_t vehicle, std::uintptr_t path);
        // void __thiscall CinematicCamera::Play(float start, int), ret 0x8
        static void __fastcall PlayHook(std::uintptr_t camera, std::uintptr_t unused, float start, std::int32_t path);
        // void __thiscall CinematicCamera::FlyAround(float phi, float theta, float radius, float playTime,
        // const Vector3* position, const char* pathName), ret 0x18
        static void __fastcall FlyAroundHook(std::uintptr_t camera, std::uintptr_t unused, float phi, float theta,
                                             float radius, float playTime, std::uintptr_t position,
                                             std::uintptr_t pathName);
        // Raises Started when the camera plays now and did not before the call that started it.
        static void TellStarted(std::uintptr_t camera, bool playedBefore);
        // ScriptCinematicEvent; false: a listener blocked the call
        static bool RaiseScriptCall(EngineProtocolScriptCinematicEvent& event);
        // An Item as the camera queues it now (its settings being set up), of that play time
        static EngineProtocolScriptCinematicEvent DescribeItem(std::uintptr_t camera, float time);
        // int __fastcall (sArgStack& arguments): the Lua method and natives (the method's this the arguments too)
        using LuaFunction = std::int32_t(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);
        static std::int32_t __fastcall LuaStartHook(std::uintptr_t arguments, std::uintptr_t unused);
        static std::int32_t __fastcall LuaUpdateHook(std::uintptr_t arguments, std::uintptr_t unused);
        static std::int32_t __fastcall LuaChangeModeHook(std::uintptr_t arguments, std::uintptr_t unused);
        static std::int32_t __fastcall AddMessageHook(std::uintptr_t arguments, std::uintptr_t unused);
        static inline LuaFunction originalLuaStart = nullptr;
        static inline LuaFunction originalLuaUpdate = nullptr;
        static inline LuaFunction originalLuaChangeMode = nullptr;
        static inline LuaFunction originalAddMessage = nullptr;
        // bool __thiscall CinematicCamera::IsWaiting(), its only caller the cinematic's step
        static bool __fastcall WaitHook(std::uintptr_t camera, std::uintptr_t unused);
        static bool IsPlaying(std::uintptr_t application);
        // There is a cinematic to skip: a camera path plays, or a camera item waits for the cinema panel's
        // lines or the next path (the game mode still the cinematic's, its end phase not reached).
        static bool IsSkippable(std::uintptr_t application);

        using SkipFunction = std::int32_t(__stdcall*)(std::uintptr_t event, std::uintptr_t application);
        using RaiseGameEventFunction = void(__fastcall*)(std::uintptr_t server, std::uintptr_t unused,
                                                         std::int32_t gameEvent);
        using StartEntryCinematicFunction = void(__fastcall*)(std::uintptr_t town, std::uintptr_t unused,
                                                              std::uintptr_t vehicle, std::uintptr_t path);
        using PlayFunction = void(__fastcall*)(std::uintptr_t camera, std::uintptr_t unused, float start,
                                               std::int32_t path);
        static inline std::uintptr_t originalSkip = 0;
        static inline PlayFunction originalPlay = nullptr;
        using FlyAroundFunction = void(__fastcall*)(std::uintptr_t camera, std::uintptr_t unused, float phi, float theta,
                                                    float radius, float playTime, std::uintptr_t position,
                                                    std::uintptr_t pathName);
        static inline FlyAroundFunction originalFlyAround = nullptr;
        using WaitFunction = bool(__fastcall*)(std::uintptr_t camera, std::uintptr_t unused);
        static inline WaitFunction originalWait = nullptr;
        static inline bool endHeld = false;      // game thread: SetEndHeld
        static inline bool endHeldTold = false;  // game thread: EndHeld was raised for this hold
        static inline RaiseGameEventFunction originalRaiseGameEvent = nullptr;
        static inline StartEntryCinematicFunction originalStartEntryCinematic = nullptr;
        static inline bool townCinematic = false;  // game thread: the playing cinematic is a town's
    };
}
