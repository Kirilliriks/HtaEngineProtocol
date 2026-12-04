// GunHooks.h
//
// The engine's gun. Every aim goes through Gun::SetTarget (function table +0x168, the same
// function for every gun class): the player's aiming hands it the point under the crosshair,
// the AI the point it shoots at, custom control (SetCustomControlWeaponsTarget) its point. It
// turns the gun and its barrel towards the point and keeps nothing of it, so it is patched to
// raise GunTargetEvent. Every reload (the player's reload key, a CompoundGun's for each of its
// guns) goes through Gun::Reload, patched to raise GunReloadEvent. (The gun's fields are read
// through the SDK's EngineGun.) Gun::SetFiring is patched once an extension listens to
// GunFiringStartedEvent: who starts a gun firing (a diagnostic). Vehicle::FireGunByPart, the
// player's fire of one gun (its order every frame, on or off), is patched once an extension
// listens to GunFireOrderEvent: a gun's order changed; FireVehicleGun gives such an order to any
// vehicle's gun.

#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

namespace Engine
{
    class GunHooks
    {
    public:
        GunHooks() = delete;

        static bool Install(std::string& errorMessage);
        static bool InstallReload(std::string& errorMessage);
        static bool InstallFiring(std::string& errorMessage);
        static bool InstallFireOrders(std::string& errorMessage);

        // The player's fire of the gun on slotName of vehicle (Vehicle::FireGunByPart): on, it
        // shoots when the game's player's would; off, it stops. True when the slot holds a part.
        static bool FireVehicleGun(std::uintptr_t vehicle, const char* slotName, bool fire);

        // The pool of shells a full gun of its kind has (its prototype's, what the workshop's
        // recharge fills the pool to); -1 when the gun is null.
        static std::int32_t GetFullShellsInPool(std::uintptr_t gun);

        // Gun::Reload without GunReloadEvent. True when the gun recharges now or its charge is full.
        static bool ReloadGun(std::uintptr_t gun);

        // The object table is reset (ObjContainerHooks::ResetSlots, a level's unload): its guns are gone and
        // their ids are given out again, so no gun's last order stays.
        static void ForgetAll() { lastFireOrders.clear(); }

    private:
        // void __thiscall SetTarget(const CVector* point, int), ret 0x8
        static void __fastcall SetTarget(std::uintptr_t gun, std::uintptr_t unused, const float* point,
                                         std::uintptr_t unknown);

        using SetTargetFunction = void(__fastcall*)(std::uintptr_t gun, std::uintptr_t unused, const float* point,
                                                    std::uintptr_t unknown);
        static inline SetTargetFunction originalSetTarget = nullptr;

        // void __thiscall Reload()
        static void __fastcall Reload(std::uintptr_t gun, std::uintptr_t unused);

        using ReloadFunction = void(__fastcall*)(std::uintptr_t gun, std::uintptr_t unused);
        static inline ReloadFunction originalReload = nullptr;

        // bool __thiscall SetFiring(bool firing), ret 0x4
        static int __fastcall SetFiring(std::uintptr_t gun, std::uintptr_t unused, int firing);

        using SetFiringFunction = int(__fastcall*)(std::uintptr_t gun, std::uintptr_t unused, int firing);
        static inline SetFiringFunction originalSetFiring = nullptr;

        // bool __thiscall Vehicle::FireGunByPart(const string* slotName, bool fire), ret 0x8
        static int __fastcall FireGunByPart(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t slotName,
                                            int fire);

        using FireGunByPartFunction = int(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused,
                                                       std::uintptr_t slotName, int fire);
        static inline FireGunByPartFunction originalFireGunByPart = nullptr;
        static inline std::unordered_map<std::int32_t, bool> lastFireOrders;  // by gun object id (game thread)
    };
}
