// TeamHooks.cpp

#include "engine/TeamHooks.h"

#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineObject.h"

#include <utility>

namespace Engine
{
    bool TeamHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.teamDecisionStep, &DecisionStep, originalDecisionStep,
                                    errorMessage);
    }

    void __fastcall TeamHooks::DecisionStep(std::uintptr_t decisions, std::uintptr_t unused, std::uintptr_t team)
    {
        const int teamObjectId = EngineObject::At(team)->GetId();
        if (EventDispatcher::HasListeners(EngineProtocolEvent_TeamDecisionStep))
        {
            EngineProtocolTeamDecisionStepEvent event{teamObjectId, reinterpret_cast<void*>(team)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_TeamDecisionStep, &event) ==
                EngineProtocolEventResult_Block)
            {
                return;
            }
        }
#ifdef ENGINE_PROTOCOL_DEBUG
        const int outerTeamObjectId = std::exchange(runningTeamObjectId, teamObjectId);
        originalDecisionStep(decisions, unused, team);
        runningTeamObjectId = outerTeamObjectId;
#else
        originalDecisionStep(decisions, unused, team);
#endif
    }
}
