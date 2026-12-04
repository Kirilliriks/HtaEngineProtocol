// RepositoryHooks.cpp

#include "engine/RepositoryHooks.h"

#include "protocol/Protocol.h"
#include "truxx/Server/ItemDesc.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/GeomRepository.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "engine/ObjContainerHooks.h"
#include "engine/TownStorages.h"

#include <vector>

namespace Engine
{
    namespace
    {
        constexpr std::int32_t ObjectItemKind = 1;  // ItemDesc: an item object (else an amount of a prototype)
        constexpr std::uintptr_t MaximumItems = 4096;

        // The item objects lying in the repository, by its entries.
        std::vector<std::int32_t> ObjectIdsIn(std::uintptr_t repository)
        {
            constexpr std::uint32_t size = hta::ItemDesc::Size;
            std::vector<std::int32_t> objectIds;
            if (repository == 0)
            {
                return objectIds;
            }
            const auto begin = reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(repository)->itemsBegin);
            const auto end = reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(repository)->itemsEnd);
            if (begin == 0 || end < begin || (end - begin) % size != 0 || (end - begin) / size > MaximumItems)
            {
                return objectIds;
            }
            for (std::uintptr_t item = begin; item < end; item += size)
            {
                if (const hta::ItemDesc& entry = *hta::ItemDesc::At(item); entry.kind == ObjectItemKind)
                {
                    objectIds.push_back(entry.objectId);
                }
            }
            return objectIds;
        }
    }

    bool RepositoryHooks::InstallItemCleanup(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.removeAllObjects, &RemoveAllObjectsHook, originalRemoveAllObjects,
                                    errorMessage) &&
               CodePatcher::Install(hooks.vehicleRemove, &VehicleRemoveHook, originalVehicleRemove, errorMessage) &&
               CodePatcher::Install(hooks.repositoryRemoveItems, &RemoveItemsHook, originalRemoveItems, errorMessage);
    }

    // The trunk's item objects first, each as a workshop drops one; the destructor deletes the trunk without them.
    void __fastcall RepositoryHooks::VehicleRemoveHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        if (!removingAll)
        {
            for (const std::int32_t objectId : ObjectIdsIn(CargoOf(vehicle)))
            {
                if (const EngineObject* const item = EngineObject::Find(objectId); item != nullptr && !item->IsRemoved())
                {
                    TownStorages::RemoveRepositoryObject(objectId);
                }
            }
        }
        originalVehicleRemove(vehicle, unused);
    }

    // What RemoveItems took out of the repository (its objects there before, in none after) is removed: the engine
    // only shows such an object, and its callers get a count, never the object.
    std::int32_t __fastcall RepositoryHooks::RemoveItemsHook(std::uintptr_t repository, std::uintptr_t unused,
                                                        std::int32_t prototypeId, std::int32_t amount)
    {
        const std::vector<std::int32_t> before = ObjectIdsIn(repository);
        const std::int32_t removed = originalRemoveItems(repository, unused, prototypeId, amount);
        for (const std::int32_t objectId : removed > 0 ? before : std::vector<std::int32_t>())
        {
            const EngineObject* const item = EngineObject::Find(objectId);
            if (item != nullptr && !item->IsRemoved() && item->GetParentRepository() == nullptr)
            {
                hta::Obj::At(item->GetAddress())->Remove();
            }
        }
        return removed;
    }

    void __fastcall RepositoryHooks::RemoveAllObjectsHook(std::uintptr_t container, std::uintptr_t unused,
                                                     std::uint32_t keepFlagged)
    {
        removingAll = true;
        originalRemoveAllObjects(container, unused, keepFlagged);
        removingAll = false;
    }

    bool RepositoryHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.repositoryPutIntoChest, &PutIntoChestHook,
                                    originalPutIntoChest, errorMessage);
    }

    bool RepositoryHooks::InstallParentChange(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.objectSetParentRepository, &SetParentRepositoryHook,
                                    originalSetParentRepository, errorMessage);
    }

    bool RepositoryHooks::InstallItemsChanges(std::string& errorMessage)
    {
        const Protocol& game = Protocol::Get();
        return (originalAddItems != nullptr ||
                CodePatcher::Install(game.hooks.vehicleAddItems, &AddItemsHook, originalAddItems, errorMessage)) &&
               (originalRemoveItemsByName != nullptr ||
                CodePatcher::Install(game.hooks.repositoryRemoveItemsByName, &RemoveItemsByNameHook,
                                     originalRemoveItemsByName, errorMessage)) &&
               (originalAddObject != nullptr ||
                CodePatcher::Install(game.hooks.vehicleAddObject, &AddObjectHook, originalAddObject, errorMessage));
    }

    bool RepositoryHooks::AddVehicleObject(std::uintptr_t vehicle, std::int32_t objectId)
    {
        const std::uintptr_t item = ObjContainerHooks::FindObject(objectId);
        const AddObjectFunction add = originalAddObject != nullptr
                                          ? originalAddObject
                                          : reinterpret_cast<AddObjectFunction>(Protocol::Get().hooks.vehicleAddObject.address);
        return vehicle != 0 && item != 0 && add != nullptr && add(vehicle, 0, item) != 0;
    }

    std::uintptr_t RepositoryHooks::CargoOf(std::uintptr_t vehicle)
    {
        return vehicle != 0 ? reinterpret_cast<std::uintptr_t>(hta::Vehicle::At(vehicle)->cargoRepository)
                            : 0;
    }

    template <typename Call>
    std::uint8_t RepositoryHooks::RaiseItemsChange(EngineProtocolRepositoryItemsChangeEvent event, Call call)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_RepositoryItemsChange))
        {
            return call();
        }
        event.stage = EngineProtocolWorkshopServiceStage_Before;
        event.done = 0;
        if (EventDispatcher::Dispatch(EngineProtocolEvent_RepositoryItemsChange, &event) == EngineProtocolEventResult_Block)
        {
            return 1;
        }
        const std::uint8_t done = call();
        event.stage = EngineProtocolWorkshopServiceStage_After;
        event.done = done != 0 ? 1 : 0;
        EventDispatcher::Dispatch(EngineProtocolEvent_RepositoryItemsChange, &event);
        return done;
    }

    std::uint8_t __fastcall RepositoryHooks::AddItemsHook(std::uintptr_t vehicle, std::uintptr_t unused, const char* name,
                                                     std::int32_t amount)
    {
        return RaiseItemsChange({EngineProtocolWorkshopServiceStage_Before, EngineProtocolRepositoryItemsChangeKind_AddItems,
                                 reinterpret_cast<void*>(vehicle), reinterpret_cast<void*>(CargoOf(vehicle)),
                                 name != nullptr ? name : "", amount, -1, 0},
                                [&] { return originalAddItems(vehicle, unused, name, amount); });
    }

    std::uint8_t __fastcall RepositoryHooks::RemoveItemsByNameHook(std::uintptr_t repository, std::uintptr_t unused,
                                                              const char* name, std::int32_t amount)
    {
        return RaiseItemsChange({EngineProtocolWorkshopServiceStage_Before,
                                 EngineProtocolRepositoryItemsChangeKind_RemoveItems, nullptr,
                                 reinterpret_cast<void*>(repository), name != nullptr ? name : "", amount, -1, 0},
                                [&] { return originalRemoveItemsByName(repository, unused, name, amount); });
    }

    std::uint8_t __fastcall RepositoryHooks::AddObjectHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t item)
    {
        return RaiseItemsChange({EngineProtocolWorkshopServiceStage_Before, EngineProtocolRepositoryItemsChangeKind_AddObject,
                                 reinterpret_cast<void*>(vehicle), reinterpret_cast<void*>(CargoOf(vehicle)), "", 1,
                                 item != 0 ? EngineObject::At(item)->GetId() : -1, 0},
                                [&] { return originalAddObject(vehicle, unused, item); });
    }

    void __fastcall RepositoryHooks::SetParentRepositoryHook(std::uintptr_t object, std::uintptr_t unused,
                                                        std::uintptr_t repository)
    {
        if (object == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_ObjectRepositoryChanged))
        {
            originalSetParentRepository(object, unused, repository);
            return;
        }
        const hta::Obj& game = *hta::Obj::At(object);
        const auto previous = reinterpret_cast<std::uintptr_t>(game.parentRepository);
        originalSetParentRepository(object, unused, repository);
        const auto current = reinterpret_cast<std::uintptr_t>(game.parentRepository);
        if (current != previous)
        {
            EngineProtocolObjectRepositoryChangedEvent event{EngineObject::At(object)->GetId(),
                                                             reinterpret_cast<void*>(object),
                                                             reinterpret_cast<void*>(current),
                                                             reinterpret_cast<void*>(previous)};
            EventDispatcher::Dispatch(EngineProtocolEvent_ObjectRepositoryChanged, &event);
        }
    }

    void __fastcall RepositoryHooks::PutIntoChestHook(std::uintptr_t repository, std::uintptr_t unused, const float* position)
    {
        if (position != nullptr && EventDispatcher::HasListeners(EngineProtocolEvent_RepositoryOverflow))
        {
            EngineProtocolRepositoryOverflowEvent event{reinterpret_cast<void*>(repository), position[0], position[1],
                                                        position[2]};
            EventDispatcher::Dispatch(EngineProtocolEvent_RepositoryOverflow, &event);
        }
        originalPutIntoChest(repository, unused, position);
    }
}
