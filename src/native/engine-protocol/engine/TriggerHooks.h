// TriggerHooks.h
//
// The engine's trigger. The game's scene logic - quests, cutscenes, ambushes - lives in
// triggers (data\maps\<level>\triggers.xml, cinematriggers.xml). A trigger's events (a time
// period, an object entering a location, a cinematic ending, a vehicle dying, ...) fire it,
// and its next update (every frame) runs its Lua script once.
//
// Trigger::Update is patched. For a trigger that did not fire it costs one read; a fired one
// raises TriggerScriptEvent before its script runs (a listener may block it: the trigger goes
// back to waiting as if it had run) and TriggerScriptFinishedEvent after.
//
// With script pausing (ScriptThreads) a fired trigger's run may leave its script paused at a message box
// (TriggerScriptFinishedEvent pausedScript); a fire meanwhile runs the script again, as any.
//
// Trigger::Activate and Deactivate are patched once TriggerActivationEvent has a listener: each raises it before it
// changes the trigger, and a listener may keep the trigger as it is.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class TriggerHooks
    {
    public:
        TriggerHooks() = delete;

        static bool Install(std::string& errorMessage);
        // Patches Activate and Deactivate (TriggerActivationEvent).
        static bool InstallActivation(std::string& errorMessage);

#ifdef ENGINE_PROTOCOL_DEBUG
        // The trigger being updated (its script may be running) on this thread, or none (empty).
        static std::string GetRunningTriggerName();
#endif

    private:
        // void __thiscall Update(float deltaTime, int), ret 0x8
        static void __fastcall Update(std::uintptr_t trigger, std::uintptr_t unused, float deltaTime,
                                      std::uintptr_t unknown);
        static void UpdateFired(std::uintptr_t trigger, std::uintptr_t unused, float deltaTime, std::uintptr_t unknown);
        // void __thiscall Activate() / Deactivate()
        static void __fastcall Activate(std::uintptr_t trigger, std::uintptr_t unused);
        static void __fastcall Deactivate(std::uintptr_t trigger, std::uintptr_t unused);
        // false: a listener blocked the change
        static bool RaiseActivation(std::uintptr_t trigger, bool active);

        using UpdateFunction = void(__fastcall*)(std::uintptr_t trigger, std::uintptr_t unused, float deltaTime,
                                                 std::uintptr_t unknown);
        static inline UpdateFunction originalUpdate = nullptr;
        using ActivationFunction = void(__fastcall*)(std::uintptr_t trigger, std::uintptr_t unused);
        static inline ActivationFunction originalActivate = nullptr;
        static inline ActivationFunction originalDeactivate = nullptr;
#ifdef ENGINE_PROTOCOL_DEBUG
        static inline thread_local std::uintptr_t runningTrigger = 0;
#endif
    };
}
