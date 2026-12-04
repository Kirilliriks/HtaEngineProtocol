// EventDispatcher.h
//
// The listeners of every event type. A hook asks HasListeners (one atomic load) and only then
// builds its event and calls Dispatch, which walks an immutable array: no lock, no allocation,
// one indirect call per listener. Adding, removing, enabling or disabling a listener builds the
// event's array anew (its enabled listeners, in the order added) and swaps it in; old arrays are
// kept until the process ends, because a hook on another thread may still walk one. A disabled listener
// is not in the array: an event whose listeners are all disabled has none (HasListeners false),
// as before its first one, and its hook calls the engine's function as it is.

#pragma once

#include "EngineProtocolApi.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

class EventDispatcher
{
public:
    EventDispatcher() = delete;

    struct Listener
    {
        std::int32_t id = 0;
        const void* owner = nullptr;  // the extension
        EngineProtocolListenerFunction function = nullptr;
        void* context = nullptr;
    };

    static bool HasListeners(EngineProtocolEventType eventType)
    {
        return lists[static_cast<std::size_t>(eventType)].load(std::memory_order_acquire) != nullptr;
    }

    // Calls the listeners in order; the first Block ends it.
    static EngineProtocolEventResult Dispatch(EngineProtocolEventType eventType, void* event)
    {
        const ListenerList* const list = lists[static_cast<std::size_t>(eventType)].load(std::memory_order_acquire);
        if (list == nullptr)
        {
            return EngineProtocolEventResult_Continue;
        }
        for (const Listener& listener : list->listeners)
        {
            if (listener.function(listener.context, event) == EngineProtocolEventResult_Block)
            {
                return EngineProtocolEventResult_Block;
            }
        }
        return EngineProtocolEventResult_Continue;
    }

    // The new listener's id (> 0). The engine hook behind the event must be installed already.
    static std::int32_t Add(const void* owner, EngineProtocolEventType eventType, EngineProtocolListenerFunction function,
                            void* context);
    static void Remove(std::int32_t listenerId);
    // Switches a listener off (not called) and on again; false when there is none of that id.
    static bool SetEnabled(std::int32_t listenerId, bool enabled);
    static void RemoveAllOf(const void* owner);

private:
    struct ListenerList
    {
        std::vector<Listener> listeners;
    };

    // The event's array made anew from its enabled listeners (changeMutex held).
    static void Publish(EngineProtocolEventType eventType);

    static inline std::array<std::atomic<const ListenerList*>, EngineProtocolEvent_Count> lists{};
};
