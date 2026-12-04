// EventDispatcher.cpp

#include "extensions/EventDispatcher.h"

#include <algorithm>
#include <memory>
#include <mutex>

namespace
{
    struct Registration
    {
        EventDispatcher::Listener listener;
        EngineProtocolEventType eventType = EngineProtocolEvent_Count;
        bool enabled = true;
    };

    std::mutex changeMutex;  // everything below, and every change of the lists
    std::int32_t nextListenerId = 1;
    std::vector<Registration> registrations;  // every listener, enabled or not, in the order added
    std::vector<std::unique_ptr<const void, void (*)(const void*)>> retiredLists;

    std::vector<Registration>::iterator FindRegistration(std::int32_t listenerId)
    {
        return std::ranges::find(registrations, listenerId,
                                 [](const Registration& registration) { return registration.listener.id; });
    }
}

void EventDispatcher::Publish(EngineProtocolEventType eventType)
{
    auto rebuilt = std::make_unique<ListenerList>();
    for (const Registration& registration : registrations)
    {
        if (registration.eventType == eventType && registration.enabled)
        {
            rebuilt->listeners.push_back(registration.listener);
        }
    }
    std::atomic<const ListenerList*>& slot = lists[static_cast<std::size_t>(eventType)];
    const ListenerList* const current = slot.load(std::memory_order_acquire);
    slot.store(rebuilt->listeners.empty() ? nullptr : rebuilt.release(), std::memory_order_release);
    if (current != nullptr)
    {
        retiredLists.emplace_back(current, [](const void* list) { delete static_cast<const ListenerList*>(list); });
    }
}

std::int32_t EventDispatcher::Add(const void* owner, EngineProtocolEventType eventType,
                                  EngineProtocolListenerFunction function, void* context)
{
    const std::lock_guard lock(changeMutex);
    const std::int32_t listenerId = nextListenerId++;
    registrations.push_back({{listenerId, owner, function, context}, eventType, true});
    Publish(eventType);
    return listenerId;
}

void EventDispatcher::Remove(std::int32_t listenerId)
{
    const std::lock_guard lock(changeMutex);
    const auto registration = FindRegistration(listenerId);
    if (registration == registrations.end())
    {
        return;
    }
    const EngineProtocolEventType eventType = registration->eventType;
    registrations.erase(registration);
    Publish(eventType);
}

bool EventDispatcher::SetEnabled(std::int32_t listenerId, bool enabled)
{
    const std::lock_guard lock(changeMutex);
    const auto registration = FindRegistration(listenerId);
    if (registration == registrations.end())
    {
        return false;
    }
    if (registration->enabled != enabled)
    {
        registration->enabled = enabled;
        Publish(registration->eventType);
    }
    return true;
}

void EventDispatcher::RemoveAllOf(const void* owner)
{
    const std::lock_guard lock(changeMutex);
    std::vector<EngineProtocolEventType> eventTypes;
    for (const Registration& registration : registrations)
    {
        if (registration.listener.owner == owner && std::ranges::find(eventTypes, registration.eventType) == eventTypes.end())
        {
            eventTypes.push_back(registration.eventType);
        }
    }
    std::erase_if(registrations, [owner](const Registration& registration) { return registration.listener.owner == owner; });
    for (const EngineProtocolEventType eventType : eventTypes)
    {
        Publish(eventType);
    }
}
