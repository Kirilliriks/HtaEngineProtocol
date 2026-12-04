// Radio.cpp

#include "engine/Radio.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Message.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"

namespace Engine
{
    bool Radio::Install(std::string& errorMessage)
    {
        return originalFirstSee != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.radioFirstSee, &FirstSeeHook, originalFirstSee, errorMessage);
    }

    // The observer is the message's sender, as first-see reads it (its own GetSender).
    void __fastcall Radio::FirstSeeHook(std::uintptr_t radio, std::uintptr_t unused, std::uintptr_t message)
    {
        if (message != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_RadioFirstSee))
        {
            hta::Message& seen = *hta::Message::At(message);
            EngineProtocolRadioFirstSeeEvent event{seen.GetSender(), seen.objectId};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_RadioFirstSee, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalFirstSee(radio, unused, message);
    }
}
