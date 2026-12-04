// EngineListener.cpp

#include "listeners/EngineListener.h"

#include "EngineProtocol.h"

bool EngineListener::Add(EngineProtocolEventType eventType, EngineProtocolListenerFunction function, void* context)
{
    if (!EngineProtocol::IsBound())
    {
        return false;
    }
    const std::int32_t listenerId =
        EngineProtocol::GetApi().AddListener(EngineProtocol::GetSelf(), eventType, function, context);
    if (listenerId == 0)
    {
        return false;
    }
    listenerIds.push_back(listenerId);
    if (EngineListenerGroup::open != nullptr)
    {
        EngineListenerGroup::open->Adopt(listenerId);
    }
    return true;
}

void EngineListenerGroup::Adopt(std::int32_t listenerId)
{
    listenerIds.push_back(listenerId);
    if (!enabled && EngineProtocol::GetApi().SetListenerEnabled != nullptr)
    {
        EngineProtocol::GetApi().SetListenerEnabled(listenerId, 0);
    }
}

void EngineListenerGroup::SetEnabled(bool newEnabled)
{
    if (newEnabled == enabled)
    {
        return;
    }
    enabled = newEnabled;
    if (!EngineProtocol::IsBound() || EngineProtocol::GetApi().SetListenerEnabled == nullptr)
    {
        return;
    }
    for (const std::int32_t listenerId : listenerIds)
    {
        EngineProtocol::GetApi().SetListenerEnabled(listenerId, enabled ? 1 : 0);
    }
}

void EngineListener::UnregisterListeners()
{
    if (listenerIds.empty() || !EngineProtocol::IsBound())
    {
        return;
    }
    for (const std::int32_t listenerId : listenerIds)
    {
        EngineProtocol::GetApi().RemoveListener(listenerId);
    }
    listenerIds.clear();
}
