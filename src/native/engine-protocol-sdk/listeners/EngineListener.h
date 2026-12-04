// EngineListener.h
//
// The base of every listener. A listener registers only the methods it needs, and the event
// type is taken from the method's parameter:
//
//     class WorldListener : public EngineListener
//     {
//     public:
//         WorldListener()
//         {
//             RegisterListener<&WorldListener::OnVehicleSpawned>();
//             RegisterListener<&WorldListener::OnVehicleDestination>();
//         }
//
//     private:
//         void OnVehicleSpawned(const VehicleSpawnedEvent& event);
//         EventResult OnVehicleDestination(const VehicleDestinationEvent& event);  // may block
//     };
//
// Events nobody registered are never raised (their engine function is not even patched).
// Registration keeps a plain function pointer and the object; dispatch is one indirect call per
// listener, without allocation or locking. The destructor unregisters, so a listener must not
// be copied or moved (its address is registered).
//
// A dispatch walks the listener list it started with to its end. So do not destroy, unregister
// or disable (EngineListenerGroup::SetEnabled) a listener of an event while that event is being
// dispatched - from one of its handlers, or from what a handler calls that raises it again: a
// disabled or unregistered one is still called in that dispatch, a destroyed one calls freed
// memory. Defer it to the start of a frame (tools/EngineProtocolScheduler, RunNextFrame).
//
// Listeners run on the thread the engine raises the event on. Listeners of the same event run
// in registration order, and extensions in their load order (alphabetical).
//
// A listener may act right in the event: block it, read and change its data, send, log, call the
// API. Three things wait for the start of a frame (tools/EngineProtocolScheduler), because the
// engine is in the middle of its own work then: showing a modal window (its loop runs inside the
// caller), removing the object the engine is working on, and loading a level or leaving it.

#pragma once

#include "EngineProtocolApi.h"
#include "listeners/EngineEvents.h"

#include <cstdint>
#include <type_traits>
#include <vector>

// Listeners switched off and on together (e.g. what an extension needs only while one of its modes
// plays): every registration any EngineListener makes between Open and Close belongs to the group.
// One registered while the group is disabled starts disabled. A listener unregistered later stays
// in the list, and switching it does nothing (ids are not given out again).
class EngineListenerGroup
{
public:
    EngineListenerGroup() = default;
    EngineListenerGroup(const EngineListenerGroup&) = delete;
    EngineListenerGroup& operator=(const EngineListenerGroup&) = delete;
    ~EngineListenerGroup() { Close(); }

    // One group is open at a time.
    void Open() { open = this; }
    void Close()
    {
        if (open == this)
        {
            open = nullptr;
        }
    }
    void SetEnabled(bool newEnabled);
    bool IsEnabled() const { return enabled; }

private:
    friend class EngineListener;
    void Adopt(std::int32_t listenerId);

    std::vector<std::int32_t> listenerIds;
    bool enabled = true;
    static inline EngineListenerGroup* open = nullptr;
};

class EngineListener
{
public:
    EngineListener() = default;
    EngineListener(const EngineListener&) = delete;
    EngineListener& operator=(const EngineListener&) = delete;
    virtual ~EngineListener() { UnregisterListeners(); }

protected:
    // Registers Method (void or EventResult Method(const SomeEvent&) or (SomeEvent&)) of the
    // derived class. False when the event is not available in this game build (logged by
    // EngineProtocol).
    template <auto Method>
    bool RegisterListener()
    {
        using Traits = MethodTraits<decltype(Method)>;
        using Event = typename Traits::Event;
        static_assert(std::is_base_of_v<EngineListener, typename Traits::Class>,
                      "RegisterListener: the method must belong to a class derived from EngineListener");
        return Add(EngineEventType<Event>::Value, &Dispatch<Method>, static_cast<typename Traits::Class*>(this));
    }

    // Every listener this object registered (also done by the destructor; a derived class whose
    // listeners must not run during its own destruction calls it in its destructor).
    void UnregisterListeners();

private:
    template <typename Method>
    struct MethodTraits;

    template <typename ClassType, typename ResultType, typename EventType>
    struct MethodTraits<ResultType (ClassType::*)(EventType&)>
    {
        using Class = ClassType;
        using Result = ResultType;
        using Event = std::remove_const_t<EventType>;
    };

    template <typename ClassType, typename ResultType, typename EventType>
    struct MethodTraits<ResultType (ClassType::*)(EventType&) const> : MethodTraits<ResultType (ClassType::*)(EventType&)>
    {
    };

    template <auto Method>
    static EngineProtocolEventResult ENGINE_PROTOCOL_CALL Dispatch(void* context, void* event)
    {
        using Traits = MethodTraits<decltype(Method)>;
        auto* const listener = static_cast<typename Traits::Class*>(context);
        auto& typedEvent = *static_cast<typename Traits::Event*>(event);
        if constexpr (std::is_void_v<typename Traits::Result>)
        {
            (listener->*Method)(typedEvent);
            return EngineProtocolEventResult_Continue;
        }
        else
        {
            static_assert(std::is_same_v<typename Traits::Result, EventResult>,
                          "a listener method returns void or EventResult");
            return static_cast<EngineProtocolEventResult>((listener->*Method)(typedEvent));
        }
    }

    bool Add(EngineProtocolEventType eventType, EngineProtocolListenerFunction function, void* context);

    std::vector<std::int32_t> listenerIds;
};
