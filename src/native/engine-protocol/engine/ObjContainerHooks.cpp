// ObjContainerHooks.cpp

#include "engine/ObjContainerHooks.h"

#include "protocol/Protocol.h"
#include "engine/GameMemory.h"
#include "stringm3d.h"
#include "truxx/Server/Objects/Base/SlotTableSlot.h"
#include "truxx/Server/Objects/Base/SlotTable.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Base/ObjContainer.h"
#include "truxx/Server/ResourceManager.h"
#include "truxx/Server/Objects/Base/PrototypeManager.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"
#include "extensions/EventDispatcher.h"
#include "engine/DynamicQuestHooks.h"
#include "engine/GunHooks.h"
#include "engine/Inventory.h"
#include "engine/PhysicObjHooks.h"
#include "engine/RelationshipHooks.h"
#include "engine/StaticAutoGunHooks.h"
#include "engine/VehicleHooks.h"
#include "memory/CodePatcher.h"
#include "objects/EngineObject.h"
#include "objects/EngineString.h"

#ifdef ENGINE_PROTOCOL_DEBUG
#include "engine/debug/CallStack.h"
#include "logging/Log.h"
#endif

#include <algorithm>
#include <chrono>

namespace Engine
{
    namespace
    {
        constexpr std::int32_t NoSlot = -1;  // end of the slots-in-use list
#ifdef ENGINE_PROTOCOL_DEBUG
        constexpr std::size_t MaximumCreationCallers = 16;  // the callers logged for a vehicle's creation
#endif
        // the game time stood still this long (real time) before it runs again: GameTimeChanged
        // (Resumed); shorter: a slow frame
        constexpr std::uint64_t ClockStoodMilliseconds = 1000;

        using FullNamesEntryFunction = std::uintptr_t(__fastcall*)(std::uintptr_t names, std::uintptr_t unused,
                                                                   const EngineStringArgument* name);

        // the table's slot at this index: its records lie SlotTableSlot::Size bytes apart
        const hta::SlotTableSlot& SlotAt(const hta::SlotTable& table, std::int32_t index)
        {
            return *reinterpret_cast<const hta::SlotTableSlot*>(table.slots +
                                                                static_cast<std::size_t>(index) * hta::SlotTableSlot::Size);
        }
    }

    bool ObjContainerHooks::InstallCreation(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.luaCreateObject, &LuaCreateObject, originalLuaCreateObject, errorMessage) &&
               CodePatcher::Install(hooks.registerObject, &RegisterObject, originalRegisterObject, errorMessage) &&
               CodePatcher::Install(hooks.createObject, &CreateObject, originalCreateObject, errorMessage);
    }

    bool ObjContainerHooks::InstallRemoval(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.resetSlots, &ResetSlots, originalResetSlots, errorMessage) &&
               CodePatcher::Install(hooks.freeSlot, &FreeSlot, originalFreeSlot, errorMessage);
    }

    bool ObjContainerHooks::InstallObjectParent(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.objectSetParent, &SetParentHook, originalSetParent, errorMessage);
    }

    void __fastcall ObjContainerHooks::SetParentHook(std::uintptr_t object, std::uintptr_t unused, std::int32_t parentId,
                                                     std::int32_t second)
    {
        if (object == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_ObjectParentChanged))
        {
            originalSetParent(object, unused, parentId, second);
            return;
        }
        const hta::Obj& game = *hta::Obj::At(object);
        const std::int32_t previous = game.parentId;
        originalSetParent(object, unused, parentId, second);
        if (game.parentId != previous)
        {
            EngineProtocolObjectParentChangedEvent event{EngineObject::At(object)->GetId(), reinterpret_cast<void*>(object),
                                                         game.parentId, previous};
            EventDispatcher::Dispatch(EngineProtocolEvent_ObjectParentChanged, &event);
        }
    }

    bool ObjContainerHooks::InstallUpdate(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.updateObjects, &Update, originalUpdate, errorMessage);
    }

    bool ObjContainerHooks::InstallGameTime(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.setGameTime, &SetClock, originalSetClock, errorMessage) &&
               InstallUpdate(errorMessage);
    }

    bool ObjContainerHooks::InstallPassToMap(std::string& errorMessage)
    {
        return originalPassToMap != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.passToMap, &PassToMap, originalPassToMap, errorMessage);
    }

    // The names are engine strings (CStr): the text pointer first.
    void __fastcall ObjContainerHooks::PassToMap(std::uintptr_t container, std::uintptr_t unused, std::uintptr_t mapName,
                                               std::uintptr_t locationName, std::int32_t angle, std::uintptr_t immediate)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_PassToMap))
        {
            const auto text = [](std::uintptr_t engineString)
            {
                const auto pointer = engineString != 0 ? EngineMemory::Read<std::uintptr_t>(engineString) : 0;
                return pointer != 0 ? reinterpret_cast<const char*>(pointer) : "";
            };
            EngineProtocolPassToMapEvent event{text(mapName), text(locationName), angle,
                                               static_cast<std::int32_t>(immediate & 0xFF)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_PassToMap, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalPassToMap(container, unused, mapName, locationName, angle, immediate);
    }

    std::uintptr_t ObjContainerHooks::GetObjectTable()
    {
        hta::ObjContainer* const container = hta::ObjContainer::Instance();
        return container != nullptr ? reinterpret_cast<std::uintptr_t>(&container->objectTable) : 0;
    }

    std::int64_t ObjContainerHooks::GetGameTime()
    {
        const hta::ObjContainer* const container = hta::ObjContainer::Instance();
        return container != nullptr ? container->gameTime : -1;
    }

    bool ObjContainerHooks::SetGameTime(std::int64_t milliseconds)
    {
        hta::ObjContainer* const container = hta::ObjContainer::Instance();
        if (container == nullptr || milliseconds < 0)
        {
            return false;
        }
        container->gameTime = milliseconds;
        return true;
    }

    std::string ObjContainerHooks::GetShownName(std::int32_t objectId)
    {
        using GetShownNameFunction = std::uintptr_t(__fastcall*)(std::uintptr_t unusedThis, std::uintptr_t unused,
                                                                 void* out, std::int32_t objectId);
        const Protocol& data = Protocol::Get();
        if (data.objects.getShownName == 0 || FindObject(objectId) == 0)
        {
            return {};
        }
        // the game's string: its text, its length, its own buffer for a short text
        alignas(16) std::uint8_t name[64]{};
        reinterpret_cast<GetShownNameFunction>(data.objects.getShownName)(0, 0, name, objectId);
        std::string shown = EngineString::GetText(reinterpret_cast<std::uintptr_t>(name));
        GameMemory::FreeString(name);
        return shown;
    }

    bool ObjContainerHooks::SetFullName(const char* objectName, const char* fullName)
    {
        const Protocol::ObjectTable& table = Protocol::Get().objects;
        hta::ObjContainer* const container = hta::ObjContainer::Instance();
        if (container == nullptr || objectName == nullptr || *objectName == '\0' || table.fullNamesEntry == 0)
        {
            return false;
        }
        const EngineStringArgument name{objectName};
        const EngineStringArgument text{fullName != nullptr ? fullName : ""};
        const std::uintptr_t entry = reinterpret_cast<FullNamesEntryFunction>(table.fullNamesEntry)(
            reinterpret_cast<std::uintptr_t>(&container->fullNames), 0, &name);
        hta::String::At(entry)->Assign(reinterpret_cast<const hta::String*>(&text));
        return true;
    }

    bool ObjContainerHooks::HasRemovedObjects()
    {
        const hta::ObjContainer* const container = hta::ObjContainer::Instance();
        return container != nullptr && container->removedObjects[0] != container->removedObjects[1];
    }

    bool ObjContainerHooks::DeleteRemovedObjects()
    {
        hta::ObjContainer* const container = hta::ObjContainer::Instance();
        if (container == nullptr || container->updating != 0)
        {
            return false;
        }
        container->DeleteRemovedObjects();
        return true;
    }

    std::uintptr_t ObjContainerHooks::FindObject(int objectId)
    {
        if (objectId < 0)
        {
            return 0;
        }
        const std::uintptr_t objectTable = GetObjectTable();
        if (objectTable == 0)
        {
            return 0;
        }
        const hta::SlotTable& table = *hta::SlotTable::At(objectTable);
        if (table.slots == nullptr)
        {
            return 0;
        }
        const hta::SlotTableSlot& slot =
            SlotAt(table, static_cast<std::int32_t>(static_cast<std::uint32_t>(objectId) & hta::SlotTable::IndexMask));
        if (slot.generation != (objectId >> hta::SlotTable::GenerationShift) || slot.inUse == 0)
        {
            return 0;
        }
        const auto object = reinterpret_cast<std::uintptr_t>(slot.object);
        // the object must know itself by this id (guards against a reused slot)
        return object != 0 && EngineObject::At(object)->GetId() == objectId ? object : 0;
    }

    bool ObjContainerHooks::IsVehicle(std::uintptr_t object)
    {
        return object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle);
    }

    int ObjContainerHooks::GetObjectIds(std::int32_t* ids, int capacity)
    {
        const std::uintptr_t objectTable = GetObjectTable();
        if (objectTable == 0)
        {
            return 0;
        }
        const hta::SlotTable& table = *hta::SlotTable::At(objectTable);
        int count = 0;
        for (std::int32_t index = table.firstInUse; table.slots != nullptr && index != NoSlot;)
        {
            const hta::SlotTableSlot& slot = SlotAt(table, index);
            const auto object = reinterpret_cast<std::uintptr_t>(slot.object);
            if (object != 0 && slot.inUse != 0)
            {
                if (ids != nullptr && count < capacity)
                {
                    ids[count] = EngineObject::At(object)->GetId();
                }
                ++count;
            }
            index = slot.nextInUse;
        }
        return count;
    }

    std::vector<std::int32_t> ObjContainerHooks::GetAllObjectIds()
    {
        std::vector<std::int32_t> ids(static_cast<std::size_t>(GetObjectIds(nullptr, 0)));
        ids.resize(std::min(ids.size(), static_cast<std::size_t>(GetObjectIds(ids.data(), static_cast<int>(ids.size())))));
        return ids;
    }

    std::uintptr_t ObjContainerHooks::GetPrototype(int prototypeId)
    {
        const hta::PrototypeManager* const manager = hta::PrototypeManager::Instance();
        if (manager == nullptr || prototypeId < 0 || manager->prototypesBegin == nullptr ||
            prototypeId >= manager->prototypesEnd - manager->prototypesBegin)
        {
            return 0;
        }
        return reinterpret_cast<std::uintptr_t>(manager->prototypesBegin[prototypeId]);
    }

    bool ObjContainerHooks::IsPrototypeAbstract(int prototypeId)
    {
        const std::uintptr_t prototype = GetPrototype(prototypeId);
        return prototype != 0 && hta::PrototypeInfo::At(prototype)->abstract != 0;
    }

    std::string_view ObjContainerHooks::GetPrototypeParentName(int prototypeId)
    {
        const std::uintptr_t prototype = GetPrototype(prototypeId);
        return prototype != 0 ? EngineMemory::ReadText(
                                    reinterpret_cast<std::uintptr_t>(hta::PrototypeInfo::At(prototype)->parentName),
                                    MaximumPrototypeTextLength)
                              : std::string_view();
    }

    std::string_view ObjContainerHooks::GetPrototypeResourceTypeName(int prototypeId)
    {
        const std::uintptr_t prototype = GetPrototype(prototypeId);
        const hta::ResourceManager* const manager = hta::ResourceManager::Instance();
        if (prototype == 0 || manager == nullptr || manager->resourceTypesBegin == nullptr)
        {
            return {};
        }
        const std::int32_t type = hta::PrototypeInfo::At(prototype)->resourceType;
        if (type < 0 || type >= manager->resourceTypesEnd - manager->resourceTypesBegin)
        {
            return {};
        }
        const std::uintptr_t resourceType = manager->resourceTypesBegin[type];
        return resourceType != 0
                   ? EngineMemory::ReadText(
                         EngineMemory::Read<std::uintptr_t>(resourceType + hta::ResourceManager::ResourceTypeName),
                         MaximumPrototypeTextLength)
                   : std::string_view();
    }

    std::uintptr_t ObjContainerHooks::GetPrototypeClass(int prototypeId)
    {
        const std::uintptr_t prototype = GetPrototype(prototypeId);
        return prototype != 0 ? hta::PrototypeInfo::At(prototype)->classDescriptor : 0;
    }

    // A script creates an object: what CreateNewObject below sees as fromScript.
    int __fastcall ObjContainerHooks::LuaCreateObject(std::uintptr_t arguments, std::uintptr_t unused)
    {
        ++luaCreationDepth;
        const int result = originalLuaCreateObject(arguments, unused);
        --luaCreationDepth;
        return result;
    }

    // Runs inside the engine, possibly in the middle of loading a level. The object is reported
    // when CreateNewObject is done: with its parts, before its creator sets it up further
    // (position, side, team).
    int __fastcall ObjContainerHooks::CreateObject(std::uintptr_t container, std::uintptr_t unused,
                                                 std::uintptr_t prototypeId, const char* objectName,
                                                 std::uintptr_t parentId, std::uintptr_t belong)
    {
        const int fromScript = luaCreationDepth > 0 ? 1 : 0;
        const char* const name = objectName != nullptr ? objectName : "";
        if (EventDispatcher::HasListeners(EngineProtocolEvent_ObjectCreating))
        {
            EngineProtocolObjectCreatingEvent event{static_cast<std::int32_t>(prototypeId), name,
                                                    static_cast<std::int32_t>(parentId),
                                                    static_cast<std::int32_t>(belong), fromScript, -1};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_ObjectCreating, &event) == EngineProtocolEventResult_Block)
            {
                return event.resultObjectId;
            }
        }
        ++creationDepth;
        const int objectId = originalCreateObject(container, unused, prototypeId, objectName, parentId, belong);
        --creationDepth;
        if (objectId >= 0)
        {
            const bool interfaceObject = IsInterfaceName(objectName);
            if (interfaceObject)
            {
                const std::lock_guard lock(interfaceMutex);
                interfaceObjectIds.insert(objectId);
            }
            EngineProtocolObjectCreatedEvent event{objectId, EngineProtocolObjectSource_Created,
                                                   static_cast<std::int32_t>(prototypeId), name, fromScript,
                                                   interfaceObject ? 1 : 0};
            ReportCreated(event);
        }
        return objectId;
    }

    // The interface hands its window objects' name constants to CreateNewObject (through
    // 0x00633FE0 / 0x00633840, which pass the pointer on): the pointer tells them apart from a
    // world object of the same name.
    bool ObjContainerHooks::IsInterfaceName(const char* objectName)
    {
        const Protocol::ObjectTable& objects = Protocol::Get().objects;
        const auto name = reinterpret_cast<std::uintptr_t>(objectName);
        return name != 0 && (name == objects.vehicleToSellName || name == objects.viewObjectName);
    }

    // Runs inside the engine: loading a saved game, and inside CreateNewObject for an object
    // with a given id (reported by CreateObject when it is done, not here).
    bool __fastcall ObjContainerHooks::RegisterObject(std::uintptr_t container, std::uintptr_t unused, std::uintptr_t object)
    {
        const bool registered = originalRegisterObject(container, unused, object);
        if (registered && creationDepth == 0)
        {
            EngineProtocolObjectCreatedEvent event{EngineObject::At(object)->GetId(), EngineProtocolObjectSource_Registered,
                                                   -1, "", luaCreationDepth > 0 ? 1 : 0, 0};
            ReportCreated(event);
        }
        return registered;
    }

    bool ObjContainerHooks::IsInterfaceObject(int objectId)
    {
        const std::lock_guard lock(interfaceMutex);
        return objectId >= 0 && interfaceObjectIds.contains(objectId);
    }

    void ObjContainerHooks::ReportCreated(EngineProtocolObjectCreatedEvent& event)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_ObjectCreated))
        {
            EventDispatcher::Dispatch(EngineProtocolEvent_ObjectCreated, &event);
        }
        const bool spawnListened = EventDispatcher::HasListeners(EngineProtocolEvent_VehicleSpawned);
#ifndef ENGINE_PROTOCOL_DEBUG
        if (!spawnListened)
        {
            return;
        }
#endif
        const std::uintptr_t object = FindObject(event.objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle))
        {
            return;
        }
#ifdef ENGINE_PROTOCOL_DEBUG
        // every vehicle and where the engine made it: which code makes the UI's vehicles, a
        // script's, a copy of another
        const EngineObject* const vehicle = EngineObject::At(object);
        Log::Write("vehicle {} '{}' (prototype {}) {}{}{}; callers{}", event.objectId, vehicle->GetName(),
                   vehicle->GetPrototypeId(),
                   event.source == EngineProtocolObjectSource_Created ? "created" : "registered",
                   event.fromScript != 0 ? " by a script" : "", event.interfaceObject != 0 ? ", interface object" : "",
                   CallStack::DescribeOwnCallers(MaximumCreationCallers));
#endif
        if (spawnListened)
        {
            EngineProtocolVehicleSpawnedEvent spawned{event.objectId, reinterpret_cast<void*>(object),
                                                      event.interfaceObject};
            EventDispatcher::Dispatch(EngineProtocolEvent_VehicleSpawned, &spawned);
        }
    }

    // Runs inside the engine's deletion pass: the object still exists (FreeSlot deletes it).
    void __fastcall ObjContainerHooks::FreeSlot(std::uintptr_t table, std::uintptr_t unused, std::uintptr_t slot,
                                              std::uintptr_t deleteObject)
    {
        if (table == GetObjectTable())
        {
            const auto object = reinterpret_cast<std::uintptr_t>(hta::SlotTableSlot::At(slot)->object);
            PhysicObjHooks::Forget(object);
            VehicleHooks::Forget(object);
            StaticAutoGunHooks::Forget(object);
            RelationshipHooks::Forget(object);
            Inventory::ForgetItemViews(object);
            if (HasRemovalListeners())
            {
                ReportRemoved(object);
            }
            if (object != 0)
            {
                const std::lock_guard lock(interfaceMutex);
                interfaceObjectIds.erase(EngineObject::At(object)->GetId());
            }
        }
        originalFreeSlot(table, unused, slot, deleteObject);
    }

    // A level was unloaded: the objects still in the table are kept alive, but leave it.
    void __fastcall ObjContainerHooks::ResetSlots(std::uintptr_t table, std::uintptr_t unused)
    {
        if (table == GetObjectTable())
        {
            PhysicObjHooks::ForgetAll();
            VehicleHooks::ForgetAll();
            StaticAutoGunHooks::ForgetAll();
            RelationshipHooks::ForgetAll();
            DynamicQuestHooks::ForgetAll();
            GunHooks::ForgetAll();
        }
        if (HasRemovalListeners() && table == GetObjectTable())
        {
            const hta::SlotTable& slots = *hta::SlotTable::At(table);
            for (std::int32_t index = slots.firstInUse; slots.slots != nullptr && index != NoSlot;)
            {
                const hta::SlotTableSlot& slot = SlotAt(slots, index);
                ReportRemoved(reinterpret_cast<std::uintptr_t>(slot.object));
                index = slot.nextInUse;
            }
        }
        if (table == GetObjectTable())
        {
            const std::lock_guard lock(interfaceMutex);
            interfaceObjectIds.clear();  // after the reports: a listener may still ask
        }
        originalResetSlots(table, unused);
    }

    // The level's frame (Server::Update, main thread): every object was updated, the triggers'
    // scripts ran. Also 3 steps of 0.01 s at the end of a level's loading. The watched physics
    // objects' moves come before the tick.
    void __fastcall ObjContainerHooks::Update(std::uintptr_t container, std::uintptr_t unused, float deltaTime,
                                            std::uintptr_t timeMode, std::uintptr_t cinematic)
    {
        const std::int64_t gameTime = GetGameTime();
        originalUpdate(container, unused, deltaTime, timeMode, cinematic);
        TrackClock(gameTime, GetGameTime());
        PhysicObjHooks::ReportMoves();
        EngineProtocolLevelTickEvent event{tickNumber++, deltaTime};
        EventDispatcher::Dispatch(EngineProtocolEvent_LevelTick, &event);
    }

    // The update moved the game time from before to after (or not): Resumed when it moves on
    // after standing still (no update moved it: a cinematic, PauseGameTime, deltaTime 0 while the
    // game is paused, no updates at all).
    void ObjContainerHooks::TrackClock(std::int64_t before, std::int64_t after)
    {
        if (before < 0 || after <= before)
        {
            return;  // no level, stands still, or started again (a reset)
        }
        const auto now = static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count());
        const std::uint64_t stood = clockRanAt != 0 ? now - clockRanAt : 0;
        clockRanAt = now;
        if (stood >= ClockStoodMilliseconds && EventDispatcher::HasListeners(EngineProtocolEvent_GameTimeChanged))
        {
            EngineProtocolGameTimeChangedEvent event{EngineProtocolGameTimeChange_Resumed,
                                                     static_cast<std::int32_t>(std::min<std::uint64_t>(stood, INT32_MAX)),
                                                     before, after};
            EventDispatcher::Dispatch(EngineProtocolEvent_GameTimeChanged, &event);
        }
    }

    // Lua SetGameTime, a saved game's load (main thread): after it, when the game time changed.
    void __fastcall ObjContainerHooks::SetClock(std::uintptr_t clock, std::uintptr_t unused, std::uintptr_t hour,
                                              std::uintptr_t minute, std::uintptr_t day, std::uintptr_t month,
                                              std::uintptr_t year)
    {
        const std::int64_t before = GetGameTime();
        originalSetClock(clock, unused, hour, minute, day, month, year);
        const std::int64_t after = GetGameTime();
        if (after != before && EventDispatcher::HasListeners(EngineProtocolEvent_GameTimeChanged))
        {
            EngineProtocolGameTimeChangedEvent event{EngineProtocolGameTimeChange_Set, 0, before, after};
            EventDispatcher::Dispatch(EngineProtocolEvent_GameTimeChanged, &event);
        }
    }

    bool ObjContainerHooks::HasRemovalListeners()
    {
        return EventDispatcher::HasListeners(EngineProtocolEvent_ObjectRemoved) ||
               EventDispatcher::HasListeners(EngineProtocolEvent_VehicleRemoved);
    }

    // ObjectRemoved for every object, then VehicleRemoved for a vehicle.
    void ObjContainerHooks::ReportRemoved(std::uintptr_t object)
    {
        if (object == 0)
        {
            return;
        }
        const int objectId = EngineObject::At(object)->GetId();
        if (EventDispatcher::HasListeners(EngineProtocolEvent_ObjectRemoved))
        {
            EngineProtocolObjectRemovedEvent event{objectId, reinterpret_cast<void*>(object)};
            EventDispatcher::Dispatch(EngineProtocolEvent_ObjectRemoved, &event);
        }
        if (EventDispatcher::HasListeners(EngineProtocolEvent_VehicleRemoved) &&
            EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle))
        {
            EngineProtocolVehicleRemovedEvent event{objectId};
            EventDispatcher::Dispatch(EngineProtocolEvent_VehicleRemoved, &event);
        }
    }
}
