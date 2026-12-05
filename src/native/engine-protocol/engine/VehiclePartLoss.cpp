// VehiclePartLoss.cpp

#include "engine/VehiclePartLoss.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/Vehicle.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"
#include "truxx/Server/Objects/Base/FloatProperty.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Chassis.h"
#include "engine/ObjContainerHooks.h"
#include "engine/WorkshopService.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "stringm3d.h"
#include "truxx/Server/Modifier.h"
#include "truxx/Server/Objects/VehiclePartNode.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace Engine
{
    namespace
    {
        // a slot name longer than this is not read (the engine's are short: "CABIN", "GUN_3")
        constexpr std::size_t MaximumSlotNameLength = 64;
        // a vehicle has a handful of wheels; more entries than this are not looked at
        constexpr int MaximumWheels = 64;
        // The modifiers Vehicle::ProcessModifier handles itself ([hooks] vehicle-process-modifier): each reads the
        // vehicle's CHASSIS part without checking that the vehicle has one.
        constexpr std::array<std::string_view, 4> ChassisModifiers{"hp", "maxhp", "fuel", "maxfuel"};

        // The slot of the vehicle's CHASSIS part, which only its death takes off in the game:
        // Vehicle::Update reads a living vehicle's chassis without checking that it is there.
        bool IsLivingChassis(std::uintptr_t vehicle, const char* slotName)
        {
            const Protocol::VehicleParts& data = Protocol::Get().vehicleParts;
            if (data.chassisSlotName == 0)
            {
                return false;  // (not known in this build: as the loss asks)
            }
            const auto chassis = EngineMemory::Read<std::uintptr_t>(data.chassisSlotName);
            return chassis != 0 && EngineMemory::ReadText(chassis, MaximumSlotNameLength) == slotName &&
                   (hta::Obj::At(vehicle)->flags & hta::Obj::DeadFlag) == 0;
        }
    }

    bool VehiclePartLoss::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.vehicleBreakOffPart, &BreakOffPartHook, originalBreakOffPart, errorMessage) &&
               CodePatcher::Install(hooks.vehicleBlowOffPart, &BlowOffPartHook, originalBlowOffPart, errorMessage);
    }

    bool VehiclePartLoss::Lose(int vehicleObjectId, const char* slotName, int wheelIndex,
                               EngineProtocolVehiclePartLoss loss, float force)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(vehicleObjectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("part loss: object {} is no vehicle", vehicleObjectId);
            return false;
        }
        const bool wheel = slotName == nullptr || slotName[0] == '\0';
        const std::uintptr_t part = wheel ? GetWheel(vehicle, wheelIndex) : WorkshopService::GetPart(vehicle, slotName);
        if (part == 0)
        {
            if (wheel)
            {
                Log::Write("part loss: vehicle {} has no wheel {}", vehicleObjectId, wheelIndex);
            }
            else
            {
                Log::Write("part loss: vehicle {} has no part in '{}'", vehicleObjectId, slotName);
            }
            return false;
        }
        if (!wheel && IsLivingChassis(vehicle, slotName))
        {
            Log::Write("part loss: vehicle {} is alive: it keeps its '{}' (only its death takes that off)",
                       vehicleObjectId, slotName);
            return false;
        }
        if (std::string errorMessage; !Install(errorMessage))
        {
            Log::Write("part loss: vehicles cannot lose parts: {}", errorMessage);
            return false;
        }
        // The HUD's contour lives on the parts' and wheels' model nodes, so a piece that breaks
        // off a contoured vehicle keeps it for good; Vehicle::Die hides it before its losses.
        if (hta::ComplexPhysicObj& complex = *hta::ComplexPhysicObj::At(vehicle); complex.contourShown != 0)
        {
            complex.HideContour();
        }
        // through the hooks: the listeners see it as any other loss
        if (loss == EngineProtocolVehiclePartLoss_BlownOff)
        {
            BlowOffPartHook(vehicle, 0, part);
        }
        else
        {
            BreakOffPartHook(vehicle, 0, part, force);
        }
        return true;
    }

    void __fastcall VehiclePartLoss::BreakOffPartHook(std::uintptr_t vehicle, std::uintptr_t unused,
                                                      std::uintptr_t part, float force)
    {
        if (part == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_VehiclePartLost))
        {
            originalBreakOffPart(vehicle, unused, part, force);
            return;
        }
        EngineProtocolVehiclePartLostEvent event = MakeEvent(EngineProtocolVehiclePartLoss_BrokenOff, vehicle, part, force);
        if (EventDispatcher::Dispatch(EngineProtocolEvent_VehiclePartLost, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        originalBreakOffPart(vehicle, unused, part, force);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_VehiclePartLost, &event);
    }

    void __fastcall VehiclePartLoss::BlowOffPartHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t part)
    {
        if (part == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_VehiclePartLost))
        {
            originalBlowOffPart(vehicle, unused, part);
            return;
        }
        EngineProtocolVehiclePartLostEvent event = MakeEvent(EngineProtocolVehiclePartLoss_BlownOff, vehicle, part, 0.0f);
        if (EventDispatcher::Dispatch(EngineProtocolEvent_VehiclePartLost, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        originalBlowOffPart(vehicle, unused, part);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_VehiclePartLost, &event);
    }

    bool VehiclePartLoss::InstallWheelBreak(std::string& errorMessage)
    {
        return originalWheelBreak != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.wheelBreak, &WheelBreakHook, originalWheelBreak, errorMessage);
    }

    bool VehiclePartLoss::InstallProcessModifier(std::string& errorMessage)
    {
        return originalProcessModifier != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.vehicleProcessModifier, &ProcessModifierHook, originalProcessModifier, errorMessage);
    }

    std::uintptr_t VehiclePartLoss::GetChassis(std::uintptr_t vehicle)
    {
        const auto slot = EngineMemory::Read<std::uintptr_t>(Protocol::Get().vehicleParts.chassisSlotName);
        return slot != 0 ? WorkshopService::GetPart(vehicle, reinterpret_cast<const char*>(slot)) : 0;
    }

    std::uint8_t __fastcall VehiclePartLoss::ProcessModifierHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t modifier)
    {
        const std::uintptr_t chassis = GetChassis(vehicle);
        if (chassis == 0)
        {
            const char* const name = reinterpret_cast<const hta::String*>(hta::Modifier::At(modifier)->name)->text;
            if (name == nullptr || std::ranges::find(ChassisModifiers, std::string_view(name)) == ChassisModifiers.end())
            {
                return originalProcessModifier(vehicle, unused, modifier);
            }
            ReportDroppedModifier(vehicle, name);
            return 1;  // handled: the object's update goes on with its next modifier and clears them all after
        }
        const float before = hta::Chassis::At(chassis)->health;
        const std::uint8_t result = originalProcessModifier(vehicle, unused, modifier);
        const float after = hta::Chassis::At(chassis)->health;
        if (after < before)
        {
            EngineProtocolVehicleHealthLostEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle), before, after};
            EventDispatcher::Dispatch(EngineProtocolEvent_VehicleHealthLost, &event);
            if (event.healthAfter != after)
            {
                hta::FloatProperty::At(reinterpret_cast<std::uintptr_t>(&hta::Chassis::At(chassis)->vehicleHealthProperty))
                    ->Set(event.healthAfter);
            }
        }
        return result;
    }

    void VehiclePartLoss::ReportDroppedModifier(std::uintptr_t vehicle, const char* modifierName)
    {
        const int objectId = EngineObject::At(vehicle)->GetId();
        if (objectId != lastDroppedVehicleId)  // the hits of a burst on one vehicle: one line
        {
            lastDroppedVehicleId = objectId;
            std::string parts;
            hta::ForEachObject(hta::Vehicle::At(vehicle)->parts, hta::MaximumParts, [&parts](std::uintptr_t part)
                               { parts += (parts.empty() ? "" : ", ") + std::string(EngineObject::At(part)->GetName()); });
            Log::Write("vehicle {} '{}' has no CHASSIS part: its '{}' modifier dropped (the game would read the missing "
                       "part); its parts: {}",
                       objectId, EngineObject::At(vehicle)->GetName(), modifierName, parts.empty() ? "none" : parts);
        }
        EngineProtocolVehicleModifierDroppedEvent event{objectId, reinterpret_cast<void*>(vehicle), modifierName};
        EventDispatcher::Dispatch(EngineProtocolEvent_VehicleModifierDropped, &event);
    }

    // The game runs Break again for a wheel broken already when it reapplies the wheel's state:
    // only the change is told.
    void __fastcall VehiclePartLoss::WheelBreakHook(std::uintptr_t wheel, std::uintptr_t unused)
    {
        if (EngineMemory::Read<std::uint8_t>(wheel + Protocol::Get().vehicleParts.wheelBroken) == 0 &&
            EventDispatcher::HasListeners(EngineProtocolEvent_VehicleWheelBroken))
        {
            const int parentId = EngineObject::At(wheel)->GetParentId();
            const std::uintptr_t vehicle = parentId >= 0 ? ObjContainerHooks::FindObject(parentId) : 0;
            if (vehicle != 0 && EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
            {
                EngineProtocolVehicleWheelBrokenEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                            EngineObject::At(wheel)->GetId(), FindWheelIndex(vehicle, wheel)};
                if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleWheelBroken, &event) == EngineProtocolEventResult_Block)
                {
                    return;
                }
            }
        }
        originalWheelBreak(wheel, unused);
    }

    std::uint32_t VehiclePartLoss::GetBrokenWheels(int vehicleObjectId)
    {
        constexpr int MaskBits = 32;
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(vehicleObjectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            return 0;
        }
        std::uint32_t broken = 0;
        for (int wheelIndex = 0; wheelIndex < MaskBits; ++wheelIndex)
        {
            const std::uintptr_t wheel = GetWheel(vehicle, wheelIndex);
            if (wheel != 0 && EngineMemory::Read<std::uint8_t>(wheel + Protocol::Get().vehicleParts.wheelBroken) != 0)
            {
                broken |= std::uint32_t{1} << wheelIndex;
            }
        }
        return broken;
    }

    bool VehiclePartLoss::BreakWheel(int vehicleObjectId, int wheelIndex)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(vehicleObjectId);
        const std::uintptr_t wheel = vehicle != 0 && EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle)
                                         ? GetWheel(vehicle, wheelIndex)
                                         : 0;
        std::string errorMessage;
        if (wheel == 0 || !InstallWheelBreak(errorMessage))
        {
            Log::Write("wheels: vehicle {} has no wheel {} to break {}", vehicleObjectId, wheelIndex, errorMessage);
            return false;
        }
        originalWheelBreak(wheel, 0);  // past the hook: no event
        return true;
    }

    // Read before the loss and raised again after it: by then the wheel left its entry, and the
    // part may be removed already (taken off, marked for deletion), though its memory stays until
    // the object table frees it at the end of the update.
    EngineProtocolVehiclePartLostEvent VehiclePartLoss::MakeEvent(EngineProtocolVehiclePartLoss loss,
                                                                  std::uintptr_t vehicle, std::uintptr_t part,
                                                                  float force)
    {
        EngineProtocolVehiclePartLostEvent event{};
        event.stage = EngineProtocolWorkshopServiceStage_Before;
        event.loss = loss;
        event.vehicleObjectId = EngineObject::At(vehicle)->GetId();
        event.vehicle = reinterpret_cast<void*>(vehicle);
        event.partObjectId = EngineObject::At(part)->GetId();
        event.part = reinterpret_cast<void*>(part);
        event.slotName = GetSlotName(part);
        event.wheelIndex = FindWheelIndex(vehicle, part);
        event.force = force;
        return event;
    }

    const char* VehiclePartLoss::GetSlotName(std::uintptr_t part)
    {
        if (!EngineObject::At(part)->IsKindOf(EngineClasses::VehiclePart))
        {
            return "";
        }
        const auto name = reinterpret_cast<std::uintptr_t>(hta::VehiclePart::At(part)->slotName);
        return name != 0 && !EngineMemory::ReadText(name, MaximumSlotNameLength).empty()
                   ? reinterpret_cast<const char*>(name)
                   : "";
    }

    int VehiclePartLoss::FindWheelIndex(std::uintptr_t vehicle, std::uintptr_t part)
    {
        for (int wheelIndex = 0; wheelIndex < MaximumWheels; ++wheelIndex)
        {
            const std::uintptr_t wheel = GetWheel(vehicle, wheelIndex);
            if (wheel == part)
            {
                return wheelIndex;
            }
        }
        return -1;
    }

    // null past the last entry and for a wheel that broke off
    std::uintptr_t VehiclePartLoss::GetWheel(std::uintptr_t vehicle, int wheelIndex)
    {
        const hta::Vehicle& game = *hta::Vehicle::At(vehicle);
        const auto begin = reinterpret_cast<std::uintptr_t>(game.wheelsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(game.wheelsEnd);
        if (begin == 0 || wheelIndex < 0 || wheelIndex >= MaximumWheels ||
            end < begin + (static_cast<std::uintptr_t>(wheelIndex) + 1) * hta::Vehicle::WheelEntrySize)
        {
            return 0;
        }
        return EngineMemory::Read<std::uintptr_t>(begin + static_cast<std::uintptr_t>(wheelIndex) * hta::Vehicle::WheelEntrySize +
                                                  hta::Vehicle::WheelEntryObject);
    }
}
