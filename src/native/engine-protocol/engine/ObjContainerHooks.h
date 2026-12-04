// ObjContainerHooks.h
//
// The engine's object container (g_ObjCont): the object table (id -> object), object creation
// and removal, and the update of the level's objects. Every new object goes through
// CreateNewObject (map loading, scripts, the engine itself); objects of a loaded saved game
// through RegisterObjectWithId. Every object leaves the table through its slot table's FreeSlot,
// except those a level unload keeps alive, which leave it when the table is reset. The server
// updates the objects once a frame while a level runs (Update). These are patched, and the Lua
// binding of g_ObjCont:CreateNewObject too (to tell a script's creation apart):
//  - ObjectCreatingEvent before an object is created (a listener may refuse it or hand out an
//    existing object instead); ObjectCreatedEvent after, then VehicleSpawnedEvent when it is a
//    vehicle (both tell when the interface made it for a window: a workshop's "VehicleToSell", an
//    object view's "TempObj");
//  - ObjectRemovedEvent when an object leaves the object table, while it still exists, then
//    VehicleRemovedEvent when it is a vehicle;
//  - LevelTickEvent when the level's objects were updated (after the watched physics objects'
//    PhysicsObjectMovedEvent, PhysicObject).
// The container also keeps the game time (its clock), which its update advances, and the objects'
// full names (object_names.xml): the names the game shows for them. GameTimeChangedEvent when the
// clock's Set changed the game time (Lua SetGameTime, a saved game's load), and when the update
// moves it on again after it stood still (a cinematic, PauseGameTime, the game paused).
// PassToMapEvent before it passes the player's vehicle to another map (a script's PassToMap, a map
// exit location, a passage object); a listener may block it (the vehicle stays in this level).

#pragma once

#include "EngineProtocolApi.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace Engine
{
    class ObjContainerHooks
    {
    public:
        ObjContainerHooks() = delete;

        // Patches object creation (ObjectCreating / ObjectCreated / VehicleSpawned).
        static bool InstallCreation(std::string& errorMessage);

        // Patches object removal (ObjectRemoved / VehicleRemoved).
        static bool InstallRemoval(std::string& errorMessage);

        // Patches Obj::SetParent (ObjectParentChanged).
        static bool InstallObjectParent(std::string& errorMessage);

        // Patches the update of the level's objects (LevelTick).
        static bool InstallUpdate(std::string& errorMessage);

        // Patches the clock's Set and the update of the level's objects (GameTimeChanged).
        static bool InstallGameTime(std::string& errorMessage);

        // Patches the pass of the player's vehicle to another map (PassToMap).
        static bool InstallPassToMap(std::string& errorMessage);

        // The object with this id, checked like the engine's GetEntityByID (generation, in use,
        // the object's own id); 0 when there is none. Any thread.
        static std::uintptr_t FindObject(int objectId);

        // Whether the object at this address is a vehicle; false for 0 (what FindObject gives for none).
        static bool IsVehicle(std::uintptr_t object);

        // The ids of the objects in the table (in its order of slots in use), up to capacity of
        // them into ids; returns how many there are. Game thread.
        static int GetObjectIds(std::int32_t* ids, int capacity);
        // Every one of them. Game thread.
        static std::vector<std::int32_t> GetAllObjectIds();

        // The prototype with this id (everything it inherits is in it); 0 for an unknown id.
        static std::uintptr_t GetPrototype(int prototypeId);
        static constexpr std::size_t MaximumPrototypeTextLength = 127;  // a prototype's or resource type's name
        // "Abstract" in the prototype's XML ([prototypes] abstract); false for an unknown id.
        static bool IsPrototypeAbstract(int prototypeId);
        // Its "ParentPrototype" (empty: none), and the name of its resource type ([prototypes]
        // resource-type, e.g. "SMALL_GUN"); empty for an unknown id.
        static std::string_view GetPrototypeParentName(int prototypeId);
        static std::string_view GetPrototypeResourceTypeName(int prototypeId);

        // The class descriptor of the objects a prototype creates; 0 for an unknown id.
        static std::uintptr_t GetPrototypeClass(int prototypeId);

        // The object with this id is one the interface made for a window (ObjectCreatedEvent's
        // interfaceObject), as far as the creations seen since InstallCreation tell. Any thread.
        static bool IsInterfaceObject(int objectId);

        // The game time in milliseconds (months of 31 days; what Lua GetGameTime gives as hour,
        // minute, day, month, year); -1 when there is no container.
        static std::int64_t GetGameTime();

        // Moves the game time there, as if that time had passed (the update advances the same
        // value); no GameTimeChangedEvent. False when there is no container.
        static bool SetGameTime(std::int64_t milliseconds);

        // The name the game shows for objects of this object name (the target info), as
        // object_names.xml's FullName; an empty one: the game's own (the prototype's name).
        // False when there is no container. Game thread.
        static bool SetFullName(const char* objectName, const char* fullName);
        // What the game shows as the object's name (the target info's: its FullName, else its
        // prototype's name in the game's language); empty for none.
        static std::string GetShownName(std::int32_t objectId);

        // Objects were removed (Lua obj:Remove, the engine's own removals) that the frame's
        // deletion pass has not deleted yet: they still lie in their repositories and chests.
        // Game thread.
        static bool HasRemovedObjects();
        // Runs the game's deletion pass now, as the server's update does once a frame: the removed objects are deleted.
        // False (nothing done) while the objects' update runs: it walks them. Game thread, outside the objects' update.
        static bool DeleteRemovedObjects();

    private:
        // int __thiscall CreateNewObject(prototypeId, objectName, parentId, belong), ret 0x10
        static int __fastcall CreateObject(std::uintptr_t container, std::uintptr_t unused, std::uintptr_t prototypeId,
                                           const char* objectName, std::uintptr_t parentId, std::uintptr_t belong);
        // bool __thiscall RegisterObjectWithId(Obj* object), ret 0x4
        static bool __fastcall RegisterObject(std::uintptr_t container, std::uintptr_t unused, std::uintptr_t object);
        // int __thiscall (Lua binding of g_ObjCont:CreateNewObject)
        static int __fastcall LuaCreateObject(std::uintptr_t arguments, std::uintptr_t unused);
        // void __thiscall SlotTable::FreeSlot(Slot* slot, bool deleteObject), ret 0x8
        static void __fastcall FreeSlot(std::uintptr_t table, std::uintptr_t unused, std::uintptr_t slot,
                                        std::uintptr_t deleteObject);
        // void __thiscall SlotTable::Reset()
        static void __fastcall ResetSlots(std::uintptr_t table, std::uintptr_t unused);
        // void __thiscall Update(float deltaTime, int timeMode, bool cinematic), ret 0xC
        static void __fastcall Update(std::uintptr_t container, std::uintptr_t unused, float deltaTime,
                                      std::uintptr_t timeMode, std::uintptr_t cinematic);
        // void __thiscall (clock)::Set(int hour, int minute, int day, int month, int year), ret 0x14
        static void __fastcall SetClock(std::uintptr_t clock, std::uintptr_t unused, std::uintptr_t hour,
                                        std::uintptr_t minute, std::uintptr_t day, std::uintptr_t month,
                                        std::uintptr_t year);
        // void __thiscall PassToMap(const CStr* mapName, const CStr* locationName, int angle,
        // bool immediate), ret 0x10
        static void __fastcall PassToMap(std::uintptr_t container, std::uintptr_t unused, std::uintptr_t mapName,
                                         std::uintptr_t locationName, std::int32_t angle, std::uintptr_t immediate);

        static bool IsInterfaceName(const char* objectName);
        static void ReportCreated(EngineProtocolObjectCreatedEvent& event);
        static bool HasRemovalListeners();
        static void ReportRemoved(std::uintptr_t object);
        static std::uintptr_t GetObjectTable();
        static void TrackClock(std::int64_t before, std::int64_t after);

        using CreateObjectFunction = int(__fastcall*)(std::uintptr_t container, std::uintptr_t unused,
                                                      std::uintptr_t prototypeId, const char* objectName,
                                                      std::uintptr_t parentId, std::uintptr_t belong);
        using RegisterObjectFunction = bool(__fastcall*)(std::uintptr_t container, std::uintptr_t unused,
                                                         std::uintptr_t object);
        using LuaCreateObjectFunction = int(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);
        using FreeSlotFunction = void(__fastcall*)(std::uintptr_t table, std::uintptr_t unused, std::uintptr_t slot,
                                                   std::uintptr_t deleteObject);
        using ResetSlotsFunction = void(__fastcall*)(std::uintptr_t table, std::uintptr_t unused);
        using UpdateFunction = void(__fastcall*)(std::uintptr_t container, std::uintptr_t unused, float deltaTime,
                                                 std::uintptr_t timeMode, std::uintptr_t cinematic);
        using SetClockFunction = void(__fastcall*)(std::uintptr_t clock, std::uintptr_t unused, std::uintptr_t hour,
                                                   std::uintptr_t minute, std::uintptr_t day, std::uintptr_t month,
                                                   std::uintptr_t year);
        // void __thiscall Obj::SetParent(int parentId, int), ret 0x8
        static void __fastcall SetParentHook(std::uintptr_t object, std::uintptr_t unused, std::int32_t parentId,
                                             std::int32_t second);
        using SetParentFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, std::int32_t parentId,
                                                    std::int32_t second);
        static inline SetParentFunction originalSetParent = nullptr;
        static inline CreateObjectFunction originalCreateObject = nullptr;
        static inline RegisterObjectFunction originalRegisterObject = nullptr;
        static inline LuaCreateObjectFunction originalLuaCreateObject = nullptr;
        static inline FreeSlotFunction originalFreeSlot = nullptr;
        static inline ResetSlotsFunction originalResetSlots = nullptr;
        static inline UpdateFunction originalUpdate = nullptr;
        static inline SetClockFunction originalSetClock = nullptr;
        using PassToMapFunction = void(__fastcall*)(std::uintptr_t container, std::uintptr_t unused, std::uintptr_t mapName,
                                                    std::uintptr_t locationName, std::int32_t angle, std::uintptr_t immediate);
        static inline PassToMapFunction originalPassToMap = nullptr;

        static inline thread_local int luaCreationDepth = 0;  // inside a script's CreateNewObject
        static inline thread_local int creationDepth = 0;     // inside CreateNewObject
        static inline std::mutex interfaceMutex;  // the engine may create objects on another thread (loading)
        static inline std::set<int> interfaceObjectIds;  // until the object leaves the table
        static inline std::uint32_t tickNumber = 0;
        // the real time (ms) of the last update that moved the game time on (0: none yet)
        static inline std::uint64_t clockRanAt = 0;
    };
}
