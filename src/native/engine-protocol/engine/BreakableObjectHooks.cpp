// BreakableObjectHooks.cpp

#include "engine/BreakableObjectHooks.h"

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/BreakableObject.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

namespace Engine
{
    bool BreakableObjectHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.breakableObjectSetState, &SetStateHook, originalSetState,
                                    errorMessage);
    }

    bool BreakableObjectHooks::SetState(std::uintptr_t object, std::int32_t state)
    {
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::BreakableObject))
        {
            return false;
        }
        // not patched (nobody listens): the engine's own function
        const SetStateFunction setState =
            originalSetState != nullptr
                ? originalSetState
                : reinterpret_cast<SetStateFunction>(Protocol::Get().hooks.breakableObjectSetState.address);
        setState(object, 0, static_cast<std::uint32_t>(state));
        return true;
    }

    // The engine does nothing for the state the object already has; the event is raised only for a change.
    void __fastcall BreakableObjectHooks::SetStateHook(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t state)
    {
        const auto newState = static_cast<std::int32_t>(state);
        const auto previousState =
            hta::BreakableObject::At(object)->state;
        if (newState != previousState && EventDispatcher::HasListeners(EngineProtocolEvent_BreakableObjectState))
        {
            EngineProtocolBreakableObjectStateEvent event{EngineObject::At(object)->GetId(),
                                                          reinterpret_cast<void*>(object), newState, previousState};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_BreakableObjectState, &event) ==
                EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalSetState(object, unused, state);
    }
}
