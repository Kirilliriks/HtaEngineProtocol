// RelationshipHooks.cpp

#include "engine/RelationshipHooks.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Relationship.h"
#include "engine/ObjContainerHooks.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>

namespace Engine
{
    bool RelationshipHooks::InstallChanges(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.relationshipSetTolerance, &ToleranceHook<EngineProtocolToleranceChangeKind_Set>,
                                    originalSetTolerance, errorMessage) &&
               CodePatcher::Install(hooks.relationshipIncTolerance,
                                    &ToleranceHook<EngineProtocolToleranceChangeKind_Increase>, originalIncTolerance,
                                    errorMessage) &&
               CodePatcher::Install(hooks.relationshipLoad, &LoadHook, originalLoad, errorMessage);
    }

    bool RelationshipHooks::GetSideRange(std::int32_t& minimum, std::int32_t& maximum)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0)
        {
            return false;
        }
        minimum = hta::Relationship::At(manager)->minimum;
        maximum = hta::Relationship::At(manager)->maximum;
        return true;
    }

    bool RelationshipHooks::GetTolerance(std::int32_t belong1, std::int32_t belong2, float& tolerance)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || (belong1 != belong2 && !IsPair(manager, belong1, belong2)))
        {
            return false;
        }
        tolerance = ReadTolerance(manager, belong1, belong2);
        return true;
    }

    bool RelationshipHooks::SetTolerance(std::int32_t belong1, std::int32_t belong2, float tolerance)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || !IsPair(manager, belong1, belong2))
        {
            return false;
        }
        // the patched writer would raise the event: its moved original then
        const ToleranceFunction setTolerance =
            originalSetTolerance != nullptr ? originalSetTolerance
                                            : reinterpret_cast<ToleranceFunction>(Protocol::Get().hooks.relationshipSetTolerance.address);
        setTolerance(manager, 0, belong1, belong2, tolerance);
        return true;
    }

    bool RelationshipHooks::SetAngersSides(int objectId, bool angers)
    {
        if (!angers)
        {
            std::erase(angryVehicles, objectId);
            return true;
        }
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("relationship: object {} is not a vehicle", objectId);
            return false;
        }
        // its entry ends with the vehicle (Forget), which the removal patch tells of
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (std::string errorMessage;
            !ObjContainerHooks::InstallRemoval(errorMessage) ||
            !CodePatcher::InstallCall(hooks.relationshipHurtCheckChassisCall, &ChassisHurtCheckHook,
                                      originalChassisHurtCheck, errorMessage) ||
            !CodePatcher::InstallCall(hooks.relationshipHurtCheckObjectCall, &ObjectHurtCheckHook,
                                      originalObjectHurtCheck, errorMessage))
        {
            Log::Write("relationship: only the player's hits change the tolerances: {}", errorMessage);
            return false;
        }
        if (std::ranges::find(angryVehicles, objectId) == angryVehicles.end())
        {
            angryVehicles.push_back(objectId);
        }
        return true;
    }

    // Only a change of a pair is an event (the writers do nothing for the same side or outside the range).
    template <EngineProtocolToleranceChangeKind Kind>
    void __fastcall RelationshipHooks::ToleranceHook(std::uintptr_t manager, std::uintptr_t unused, std::int32_t belong1,
                                                std::int32_t belong2, float value)
    {
        const ToleranceFunction original =
            Kind == EngineProtocolToleranceChangeKind_Set ? originalSetTolerance : originalIncTolerance;
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_ToleranceChange) || !IsPair(manager, belong1, belong2))
        {
            original(manager, unused, belong1, belong2, value);
            return;
        }
        EngineProtocolToleranceChangeEvent event{Kind, EngineProtocolWorkshopServiceStage_Before, belong1, belong2, value, 0.0f};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_ToleranceChange, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        original(manager, unused, belong1, belong2, value);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        event.tolerance = ReadTolerance(manager, belong1, belong2);
        EventDispatcher::Dispatch(EngineProtocolEvent_ToleranceChange, &event);
    }

    std::uint32_t __fastcall RelationshipHooks::LoadHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t node,
                                                    std::uintptr_t argument)
    {
        const std::uint32_t result = originalLoad(manager, unused, node, argument);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_ToleranceChange))
        {
            EngineProtocolToleranceChangeEvent event{EngineProtocolToleranceChangeKind_Loaded,
                                                     EngineProtocolWorkshopServiceStage_After, -1, -1, 0.0f, 0.0f};
            EventDispatcher::Dispatch(EngineProtocolEvent_ToleranceChange, &event);
        }
        return result;
    }

    bool __fastcall RelationshipHooks::ChassisHurtCheckHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        return originalChassisHurtCheck(vehicle, unused) || AngersSides(vehicle);
    }

    bool __fastcall RelationshipHooks::ObjectHurtCheckHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        return originalObjectHurtCheck(vehicle, unused) || AngersSides(vehicle);
    }

    std::uintptr_t RelationshipHooks::GetManager()
    {
        return reinterpret_cast<std::uintptr_t>(hta::Relationship::Instance());
    }

    bool RelationshipHooks::IsPair(std::uintptr_t manager, std::int32_t belong1, std::int32_t belong2)
    {
        const std::int32_t minimum = hta::Relationship::At(manager)->minimum;
        const std::int32_t maximum = hta::Relationship::At(manager)->maximum;
        return belong1 != belong2 && belong1 >= minimum && belong1 <= maximum && belong2 >= minimum &&
               belong2 <= maximum;
    }

    float RelationshipHooks::ReadTolerance(std::uintptr_t manager, std::int32_t belong1, std::int32_t belong2)
    {
        return hta::Relationship::At(manager)->GetTolerance(belong1, belong2);
    }

    bool RelationshipHooks::AngersSides(std::uintptr_t vehicle)
    {
        return !angryVehicles.empty() && std::ranges::find(angryVehicles, EngineObject::At(vehicle)->GetId()) !=
                                             angryVehicles.end();
    }

    void RelationshipHooks::Forget(std::uintptr_t object)
    {
        if (object != 0 && !angryVehicles.empty())
        {
            std::erase(angryVehicles, EngineObject::At(object)->GetId());
        }
    }
}
