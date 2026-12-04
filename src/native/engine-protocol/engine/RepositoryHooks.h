// RepositoryHooks.h
//
// The engine's repositories: a grid of items (a vehicle's cargo, its ground repository while the
// player takes chests, a town's store). What is left in one can go into a new chest on the ground
// (PutIntoChest: a vehicle's items that do not fit into its cargo, the rest of the chests the
// player took); that is patched to raise RepositoryOverflowEvent first. An object put into one or
// taken out (Obj::SetParentRepository: a workshop's trucks for sale lie in its "Vehicles"
// repository) raises ObjectRepositoryChangedEvent. The functions the scripts' Lua methods change a
// trunk with (Vehicle::AddItems, RemoveItemsByName, Vehicle::AddObject) raise
// RepositoryItemsChangeEvent before (a listener may block the change: the call returns true, as
// done) and after.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class RepositoryHooks
    {
    public:
        RepositoryHooks() = delete;

        static bool Install(std::string& errorMessage);

        // Patches Obj::SetParentRepository (ObjectRepositoryChanged).
        static bool InstallParentChange(std::string& errorMessage);
        // Patches Vehicle::AddItems, RemoveItemsByName and Vehicle::AddObject (RepositoryItemsChange).
        static bool InstallItemsChanges(std::string& errorMessage);
        // Vehicle::AddObject (no event): the object, lying in no repository, into the vehicle's cargo, else onto its
        // ground and into a box by it. False: no such object, or neither took it.
        static bool AddVehicleObject(std::uintptr_t vehicle, std::int32_t objectId);
        // Patches Vehicle::Remove, Repository::RemoveItems and RemoveAllObjects (no event), at the start: the item
        // objects in a removed vehicle's trunk, and the ones RemoveItems takes out, are removed too. The engine leaves
        // them in the game, held by nothing, until the level unloads: it deletes a vehicle's trunk without them, and
        // RemoveItems only shows an object it takes out.
        static bool InstallItemCleanup(std::string& errorMessage);

    private:
        // void __thiscall Obj::SetParentRepository(Repository* repository), ret 0x4
        static void __fastcall SetParentRepositoryHook(std::uintptr_t object, std::uintptr_t unused,
                                                       std::uintptr_t repository);
        // void __thiscall PutIntoChest(const CVector* position), ret 0x4
        static void __fastcall PutIntoChestHook(std::uintptr_t repository, std::uintptr_t unused, const float* position);

        using PutIntoChestFunction = void(__fastcall*)(std::uintptr_t repository, std::uintptr_t unused,
                                                       const float* position);
        using SetParentRepositoryFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused,
                                                              std::uintptr_t repository);
        static inline PutIntoChestFunction originalPutIntoChest = nullptr;
        static inline SetParentRepositoryFunction originalSetParentRepository = nullptr;

        // bool __thiscall Vehicle::AddItems(const char* name, int amount), ret 0x8; the same for
        // RemoveItemsByName on a repository (the name a plain C string, no engine string)
        using ItemsFunction = std::uint8_t(__fastcall*)(std::uintptr_t owner, std::uintptr_t unused,
                                                        const char* name, std::int32_t amount);
        // bool __thiscall Vehicle::AddObject(Obj* item), ret 0x4
        using AddObjectFunction = std::uint8_t(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused,
                                                            std::uintptr_t item);
        static std::uint8_t __fastcall AddItemsHook(std::uintptr_t vehicle, std::uintptr_t unused, const char* name,
                                                    std::int32_t amount);
        static std::uint8_t __fastcall RemoveItemsByNameHook(std::uintptr_t repository, std::uintptr_t unused,
                                                             const char* name, std::int32_t amount);
        static std::uint8_t __fastcall AddObjectHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t item);
        // Before (blocked: true, nothing done), the call, After.
        template <typename Call>
        static std::uint8_t RaiseItemsChange(EngineProtocolRepositoryItemsChangeEvent event, Call call);
        static std::uintptr_t CargoOf(std::uintptr_t vehicle);
        // void __thiscall Vehicle::Remove(); void __thiscall RemoveAllObjects(bool), ret 0x4 (the bool in a dword)
        using RemoveFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused);
        using RemoveAllObjectsFunction = void(__fastcall*)(std::uintptr_t container, std::uintptr_t unused,
                                                           std::uint32_t keepFlagged);
        // int __thiscall Repository::RemoveItems(int prototypeId, int amount), ret 0x8
        using RemoveItemsFunction = std::int32_t(__fastcall*)(std::uintptr_t repository, std::uintptr_t unused,
                                                              std::int32_t prototypeId, std::int32_t amount);
        static void __fastcall VehicleRemoveHook(std::uintptr_t vehicle, std::uintptr_t unused);
        static std::int32_t __fastcall RemoveItemsHook(std::uintptr_t repository, std::uintptr_t unused,
                                                       std::int32_t prototypeId, std::int32_t amount);
        static void __fastcall RemoveAllObjectsHook(std::uintptr_t container, std::uintptr_t unused,
                                                    std::uint32_t keepFlagged);
        static inline RemoveFunction originalVehicleRemove = nullptr;
        static inline RemoveItemsFunction originalRemoveItems = nullptr;
        static inline RemoveAllObjectsFunction originalRemoveAllObjects = nullptr;
        static inline bool removingAll = false;  // RemoveAllObjects runs: it removes every object itself
        static inline ItemsFunction originalAddItems = nullptr;
        static inline ItemsFunction originalRemoveItemsByName = nullptr;
        static inline AddObjectFunction originalAddObject = nullptr;
    };
}
