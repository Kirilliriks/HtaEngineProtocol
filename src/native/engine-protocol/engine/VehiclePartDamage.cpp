// VehiclePartDamage.cpp

#include "engine/VehiclePartDamage.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "engine/VehicleHooks.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/engine/AnimModel.h"
#include "truxx/engine/scene/nodes/sgAnimatedModelNode.h"
#include "truxx/engine/scene/servers/serverAnimatedModel.h"
#include "engine/ObjContainerHooks.h"
#include "engine/WorkshopService.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace Engine
{
    namespace
    {
        // a slot name longer than this is not read (the engine's are short: "CABIN", "GUN_3")
        constexpr std::size_t MaximumSlotNameLength = 64;
        // GroupsHealth has Main and Breakable1..14; a model with more is not believed
        constexpr std::int32_t MaximumGroups = 64;
        constexpr std::int32_t MaximumStates = 256;  // a state is a byte
        // EngineProtocolPartHit is what DamageGroup takes (Vehicle::GroupDamage): the hit vectors,
        // the amount at +0x24, the decal at +0x28
        static_assert(sizeof(EngineProtocolPartHit) == 0x2C && offsetof(EngineProtocolPartHit, amount) == 0x24 &&
                      offsetof(EngineProtocolPartHit, decal) == 0x28);


    }

    bool VehiclePartDamage::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.vehiclePartDamageGroup, &DamageGroupHook, originalDamageGroup, errorMessage) &&
               CodePatcher::Install(hooks.vehiclePartRepairGroups, &RepairGroupsHook, originalRepairGroups, errorMessage);
    }

    void VehiclePartDamage::DamageGroup(std::uintptr_t part, const void* damage)
    {
        const auto damageGroup = originalDamageGroup != nullptr
                                     ? originalDamageGroup
                                     : reinterpret_cast<DamageGroupFunction>(Protocol::Get().hooks.vehiclePartDamageGroup.address);
        damageGroup(part, 0, damage);
        Raise(part, EngineProtocolVehiclePartHealthChange_Hit, damage);
    }

    // As a hit runs it, on a part with its model (DamageGroup finds the hit group on the model).
    bool VehiclePartDamage::ReplayHit(std::uintptr_t vehicle, const char* slotName, const EngineProtocolPartHit& hit)
    {
        const std::uintptr_t part = WorkshopService::GetPart(vehicle, slotName);
        Model model;
        if (!FindModel(part, model))
        {
            return false;
        }
        EngineProtocolPartHit damage = hit;
        damage.amount = std::max(damage.amount, 0.0f);
        const std::int32_t outerSource = SetDamageSource(-1);
        DamageGroup(part, &damage);
        SetDamageSource(outerSource);
        return true;
    }

    // After the hit (its group may not have changed: the vectors missed every group, or the part
    // has a single state); the listener reads what it needs.
    void __fastcall VehiclePartDamage::DamageGroupHook(std::uintptr_t part, std::uintptr_t unused, const void* damage)
    {
        originalDamageGroup(part, unused, damage);
        Raise(part, EngineProtocolVehiclePartHealthChange_Hit, damage);
    }

    // The part's health property tells it every change (its function table +0x164, old value);
    // only a rise changes the groups, but every change is raised: the part's own health changed.
    void __fastcall VehiclePartDamage::RepairGroupsHook(std::uintptr_t part, std::uintptr_t unused, float oldHealth)
    {
        originalRepairGroups(part, unused, oldHealth);
        Raise(part, EngineProtocolVehiclePartHealthChange_Health, nullptr);
    }

    void VehiclePartDamage::Raise(std::uintptr_t part, EngineProtocolVehiclePartHealthChange change, const void* damage)
    {
        if (part == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_VehiclePartHealthChanged))
        {
            return;
        }
        EngineProtocolVehiclePartHealthChangedEvent event{};
        event.change = change;
        const std::uintptr_t vehicle = VehicleHooks::FindOwnerVehicle(part);
        event.vehicleObjectId = vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1;
        event.vehicle = reinterpret_cast<void*>(vehicle);
        event.partObjectId = EngineObject::At(part)->GetId();
        event.part = reinterpret_cast<void*>(part);
        const auto name = reinterpret_cast<std::uintptr_t>(hta::VehiclePart::At(part)->slotName);
        event.slotName = name != 0 && !EngineMemory::ReadText(name, MaximumSlotNameLength).empty()
                             ? reinterpret_cast<const char*>(name)
                             : "";
        EngineProtocolPartHit hit{};
        event.damageSourceObjectId = -1;
        if (change == EngineProtocolVehiclePartHealthChange_Hit && damage != nullptr)
        {
            std::memcpy(&hit, damage, sizeof(hit));
            event.damageSourceObjectId = damageSource;
            event.hit = &hit;
        }
        EventDispatcher::Dispatch(EngineProtocolEvent_VehiclePartHealthChanged, &event);
    }

    // As DamageGroup and RepairGroups find it: the instance through the model node's interface,
    // the description through its resources; the part's records must be as many as its groups.
    bool VehiclePartDamage::FindModel(std::uintptr_t part, Model& model)
    {
        if (part == 0 || !EngineObject::At(part)->IsKindOf(EngineClasses::VehiclePart))
        {
            return false;
        }
        // a vehicle part's model node is an SgAnimatedModelNode, as DamageGroup takes it
        hta::SgAnimatedModelNode* const node = static_cast<hta::SgAnimatedModelNode*>(hta::VehiclePart::At(part)->modelNode);
        if (node == nullptr)
        {
            return false;
        }
        node->GetInterface(hta::SgAnimatedModelNode::ModelInstanceInterface, &model.instance);
        auto* const resources = static_cast<hta::AnimatedModelsServer*>(node->GetResources());
        if (model.instance == 0 || resources == nullptr)
        {
            return false;
        }
        resources->Get(node->modelIndex, hta::AnimatedModelsServer::ModelType, &model.description);
        if (model.description == 0)
        {
            return false;
        }
        // the model's skin parts are the part's damage groups
        const auto groupsBegin = reinterpret_cast<std::uintptr_t>(hta::AnimModel::At(model.description)->skinPartsBegin);
        const auto groupsEnd = reinterpret_cast<std::uintptr_t>(hta::AnimModel::At(model.description)->skinPartsEnd);
        model.records = reinterpret_cast<std::uintptr_t>(hta::VehiclePart::At(part)->groupsBegin);
        const auto recordsEnd = reinterpret_cast<std::uintptr_t>(hta::VehiclePart::At(part)->groupsEnd);
        if (groupsBegin == 0 || groupsEnd < groupsBegin || model.records == 0 || recordsEnd < model.records ||
            EngineMemory::Read<std::uintptr_t>(model.instance + hta::SgAnimatedModelNode::InstanceStates) == 0)
        {
            return false;
        }
        const auto groupCount = static_cast<std::int32_t>((groupsEnd - groupsBegin) / hta::AnimModel::SkinPartSize);
        if (groupCount > MaximumGroups ||
            static_cast<std::int32_t>((recordsEnd - model.records) / hta::VehiclePart::GroupSize) != groupCount)
        {
            return false;
        }
        model.groupCount = groupCount;
        return true;
    }

    std::int32_t VehiclePartDamage::GetStateCount(const Model& model, std::int32_t group)
    {
        // a group's states are its skin part's variants
        const std::uintptr_t skinPart = reinterpret_cast<std::uintptr_t>(hta::AnimModel::At(model.description)->skinPartsBegin) +
                                        static_cast<std::uintptr_t>(group) * hta::AnimModel::SkinPartSize;
        const auto begin = EngineMemory::Read<std::uintptr_t>(skinPart + hta::AnimModel::SkinPartVariants);
        const auto end = EngineMemory::Read<std::uintptr_t>(skinPart + hta::AnimModel::SkinPartVariantsEnd);
        if (begin == 0 || end < begin)
        {
            return 0;
        }
        return std::min(static_cast<std::int32_t>((end - begin) / hta::AnimModel::SkinPartVariantSize), MaximumStates);
    }

    std::int32_t VehiclePartDamage::GetGroups(std::uintptr_t vehicle, const char* slotName,
                                              EngineProtocolPartGroup* groups, std::int32_t capacity)
    {
        Model model;
        if (!FindModel(WorkshopService::GetPart(vehicle, slotName), model))
        {
            return -1;
        }
        const auto states = EngineMemory::Read<std::uintptr_t>(model.instance + hta::SgAnimatedModelNode::InstanceStates);
        for (std::int32_t group = 0; group < model.groupCount && group < capacity && groups != nullptr; ++group)
        {
            const std::uintptr_t record = model.records + static_cast<std::uintptr_t>(group) * hta::VehiclePart::GroupSize;
            groups[group].health = EngineMemory::Read<float>(record + hta::VehiclePart::GroupHealth);
            groups[group].maximum = EngineMemory::Read<float>(record + hta::VehiclePart::GroupMaximum);
            groups[group].state = EngineMemory::Read<std::uint8_t>(states + static_cast<std::uintptr_t>(group));
            groups[group].stateCount = GetStateCount(model, group);
        }
        return model.groupCount;
    }

    // The states as DamageGroup puts a changed one on the model (0x006D855D..0x006D857E): the
    // instance's byte, the description applied to the instance twice, the part's model state, its
    // model updated. Not its effects (the parts flying off, the broken group's fire, the sound).
    bool VehiclePartDamage::SetGroups(std::uintptr_t vehicle, const char* slotName,
                                      const EngineProtocolPartGroup* groups, std::int32_t count)
    {
        const std::uintptr_t part = WorkshopService::GetPart(vehicle, slotName);
        Model model;
        if (groups == nullptr || !FindModel(part, model) || count != model.groupCount)
        {
            return false;
        }
        const auto states = EngineMemory::Read<std::uintptr_t>(model.instance + hta::SgAnimatedModelNode::InstanceStates);
        bool changed = false;
        for (std::int32_t group = 0; group < count; ++group)
        {
            const std::uintptr_t record = model.records + static_cast<std::uintptr_t>(group) * hta::VehiclePart::GroupSize;
            const float maximum = EngineMemory::Read<float>(record + hta::VehiclePart::GroupMaximum);
            EngineMemory::Write<float>(record + hta::VehiclePart::GroupHealth,
                                       std::clamp(groups[group].health, 0.0f, std::max(maximum, 0.0f)));
            const std::int32_t stateCount = GetStateCount(model, group);
            if (stateCount < 2)
            {
                continue;  // DamageGroup leaves such a group's state alone too
            }
            const auto state = static_cast<std::uint8_t>(std::clamp(groups[group].state, 0, stateCount - 1));
            if (EngineMemory::Read<std::uint8_t>(states + static_cast<std::uintptr_t>(group)) != state)
            {
                EngineMemory::Write<std::uint8_t>(states + static_cast<std::uintptr_t>(group), state);
                changed = true;
            }
        }
        if (changed)
        {
            hta::AnimModel& animModel = *hta::AnimModel::At(model.description);
            animModel.ApplyStates(reinterpret_cast<void*>(model.instance));
            animModel.ApplyStateNodes(reinterpret_cast<void*>(model.instance));
            hta::VehiclePart::At(part)->modelState = EngineMemory::Read<std::int32_t>(model.instance);
            hta::VehiclePart::At(part)->UpdateModel();
        }
        return true;
    }
}
