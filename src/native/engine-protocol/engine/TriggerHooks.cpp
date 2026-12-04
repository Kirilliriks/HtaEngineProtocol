// TriggerHooks.cpp

#include "engine/TriggerHooks.h"
#include "truxx/Server/Objects/Trigger.h"

#include "engine/ScriptThreads.h"
#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineTrigger.h"

#include <utility>

namespace Engine
{
    namespace
    {
        // The name the engine keeps (zero-terminated), as the events hand it on.
        const char* GetNameText(std::uintptr_t trigger)
        {
            const char* const name = hta::Obj::At(trigger)->name;
            return name != nullptr ? name : "";
        }

        // The first object its game events noted (the one that fired it), -1: none.
        std::int32_t GetEventObjectId(std::uintptr_t trigger)
        {
            const hta::Trigger& game = *hta::Trigger::At(trigger);
            return game.notedObjectsBegin != nullptr && game.notedObjectsEnd > game.notedObjectsBegin
                       ? *game.notedObjectsBegin
                       : -1;
        }

        // The id of the game event that fired it last, -1: not known.
        std::int32_t GetFiredEventId(std::uintptr_t trigger)
        {
            return hta::Trigger::At(trigger)->firedEvent;
        }
    }

    bool TriggerHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.triggerUpdate, &Update, originalUpdate, errorMessage);
    }

    bool TriggerHooks::InstallActivation(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.triggerActivate, &Activate, originalActivate, errorMessage) &&
               CodePatcher::Install(hooks.triggerDeactivate, &Deactivate, originalDeactivate, errorMessage);
    }

    bool TriggerHooks::RaiseActivation(std::uintptr_t trigger, bool active)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_TriggerActivation))
        {
            return true;
        }
        EngineProtocolTriggerActivationEvent event{EngineObject::At<EngineTrigger>(trigger)->GetId(),
                                                   reinterpret_cast<void*>(trigger), GetNameText(trigger), active ? 1 : 0};
        return EventDispatcher::Dispatch(EngineProtocolEvent_TriggerActivation, &event) != EngineProtocolEventResult_Block;
    }

    void __fastcall TriggerHooks::Activate(std::uintptr_t trigger, std::uintptr_t unused)
    {
        if (RaiseActivation(trigger, true))
        {
            originalActivate(trigger, unused);
        }
    }

    void __fastcall TriggerHooks::Deactivate(std::uintptr_t trigger, std::uintptr_t unused)
    {
        if (RaiseActivation(trigger, false))
        {
            originalDeactivate(trigger, unused);
        }
    }

    // Every trigger, every frame: one read unless it fired.
    void __fastcall TriggerHooks::Update(std::uintptr_t trigger, std::uintptr_t unused, float deltaTime,
                                    std::uintptr_t unknown)
    {
#ifdef ENGINE_PROTOCOL_DEBUG
        const std::uintptr_t outerTrigger = std::exchange(runningTrigger, trigger);
#endif
        if (EngineObject::At<EngineTrigger>(trigger)->GetState() == EngineTrigger::State::Fired &&
            (EventDispatcher::HasListeners(EngineProtocolEvent_TriggerScript) ||
             EventDispatcher::HasListeners(EngineProtocolEvent_TriggerScriptFinished) || ScriptThreads::IsEnabled()))
        {
            UpdateFired(trigger, unused, deltaTime, unknown);
        }
        else
        {
            originalUpdate(trigger, unused, deltaTime, unknown);
        }
#ifdef ENGINE_PROTOCOL_DEBUG
        runningTrigger = outerTrigger;
#endif
    }

    void TriggerHooks::UpdateFired(std::uintptr_t trigger, std::uintptr_t unused, float deltaTime, std::uintptr_t unknown)
    {
        EngineTrigger* const view = EngineObject::At<EngineTrigger>(trigger);
        EngineProtocolTriggerScriptEvent starting{view->GetId(), reinterpret_cast<void*>(trigger), GetNameText(trigger),
                                                  GetEventObjectId(trigger), GetFiredEventId(trigger)};
        const bool blocked =
            EventDispatcher::Dispatch(EngineProtocolEvent_TriggerScript, &starting) == EngineProtocolEventResult_Block;
        if (blocked)
        {
            // back to waiting as if it had run (the update still marks it as updated)
            view->SetState(EngineTrigger::State::Waiting);
        }
        ScriptThreads::BeginTriggerRun(blocked ? 0 : trigger);
        originalUpdate(trigger, unused, deltaTime, unknown);
        const std::int32_t pausedScript = ScriptThreads::EndTriggerRun();

        // it runs its script after setting its state back to waiting (or the script deactivated
        // it); still fired: not updated before, it runs on a later update
        const bool ran = !blocked && view->GetState() != EngineTrigger::State::Fired;
        EngineProtocolTriggerScriptFinishedEvent finished{starting.triggerObjectId, starting.trigger,
                                                          starting.triggerName, ran ? 1 : 0, blocked ? 1 : 0, pausedScript};
        EventDispatcher::Dispatch(EngineProtocolEvent_TriggerScriptFinished, &finished);
    }

#ifdef ENGINE_PROTOCOL_DEBUG
    std::string TriggerHooks::GetRunningTriggerName()
    {
        return runningTrigger != 0 ? std::string(GetNameText(runningTrigger)) : std::string();
    }
#endif
}
