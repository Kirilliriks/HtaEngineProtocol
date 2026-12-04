// ScriptMessageBoxes.cpp

#include "engine/ScriptMessageBoxes.h"

#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"

#include <utility>

namespace Engine
{
    namespace
    {
        // ShowMsgBox: the manager in ecx, the message id in eax, the pause on the stack
        const CodePatcher::RegisterConvention ShowConvention{{CodePatcher::Register::Ecx, CodePatcher::Register::Eax},
                                                             1};
    }

    bool ScriptMessageBoxes::Install(std::string& errorMessage)
    {
        return originalShow != 0 ||
               CodePatcher::Install(Protocol::Get().hooks.messageBoxShow, ShowConvention,
                                    reinterpret_cast<const void*>(&ShowHook), originalShow, errorMessage);
    }

    void ScriptMessageBoxes::SetRaised(std::optional<std::int32_t> answer)
    {
        raised = true;
        raisedAnswer = answer;
    }

    void ScriptMessageBoxes::ClearRaised()
    {
        raised = false;
        raisedAnswer.reset();
    }

    std::int32_t __stdcall ScriptMessageBoxes::ShowHook(std::uintptr_t manager, std::int32_t messageId,
                                                        std::uint32_t pause)
    {
        const auto show = reinterpret_cast<ShowFunction>(originalShow);
        const bool raisedBefore = std::exchange(raised, false);
        if (const std::optional<std::int32_t> answer = std::exchange(raisedAnswer, std::nullopt); raisedBefore && answer)
        {
            return *answer;
        }
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_MessageBox))
        {
            return show(manager, messageId, pause);
        }
        // the pause is a bool: only its low byte counts
        EngineProtocolMessageBoxEvent event{EngineProtocolWorkshopServiceStage_Before, messageId,
                                            (pause & 0xFF) != 0 ? 1 : 0, NoAnswer};
        // Pause is no answer: this box cannot pause its script (pausable 0), so it shows
        if (!raisedBefore &&
            EventDispatcher::Dispatch(EngineProtocolEvent_MessageBox, &event) == EngineProtocolEventResult_Block &&
            event.result != EngineProtocolMessageBoxResult_Pause)
        {
            return event.result;
        }
        event.result = show(manager, messageId, pause);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_MessageBox, &event);
        return event.result;
    }
}
