// StaticAutoGunHooks.h
//
// The level's turrets ([static-auto-gun], class StaticAutoGun): a gun of the level standing on its
// own (its pillbox "DOT" and its gun "CANNON"), not a Vehicle. Patched:
//  - its think ([hooks] static-auto-gun-think): the target search every 1 .. 1.5 s, then aiming the
//    gun at the target and firing while aimed. A turret an extension controls (SetControlled) runs
//    only the physics object's base update ([physic-obj] update) instead: no search, no aiming, no
//    firing of its own - its gun (GetGun) turns and fires only as the extension tells it;
//  - its damage ([hooks] static-auto-gun-damage): StaticAutoGunDamageEvent, which can block it;
//    Damage applies an amount through the game's own function without the event;
//  - its death ([hooks] static-auto-gun-die): StaticAutoGunDestroyedEvent once it died.
// Each is installed when an extension listens to its event (or calls what needs it).

#pragma once

#include <cstdint>
#include <string>
#include <unordered_set>

namespace Engine
{
    class StaticAutoGunHooks
    {
    public:
        StaticAutoGunHooks() = delete;

        static bool InstallThink(std::string& errorMessage);    // SetControlled
        static bool InstallDamage(std::string& errorMessage);   // StaticAutoGunDamageEvent
        static bool InstallDie(std::string& errorMessage);      // StaticAutoGunDestroyedEvent

        // controlled: the turret's update is only the base update; not controlled: its own again.
        // It ends with the turret. False when the think cannot be patched (logged).
        static bool SetControlled(std::uintptr_t turret, bool controlled);
        // The object leaves the object table (ObjectContainer's removal patch), so its id may name
        // another one later; ForgetAll: the table is reset (a level's unload). Game thread.
        static void Forget(std::uintptr_t object);
        static void ForgetAll() { controlled.clear(); }

        // Its gun (the part "CANNON"); 0 once its death took it off.
        static std::uintptr_t GetGun(std::uintptr_t turret);

        // The turret's own Damage with that amount and source (-1: none), without the event.
        static bool Damage(std::uintptr_t turret, float amount, std::int32_t damageSourceObjectId);

    private:
        // void __thiscall StaticAutoGun::Think(float step, void* context), ret 0x8
        static void __fastcall ThinkHook(std::uintptr_t turret, std::uintptr_t unused, float step, std::uintptr_t context);
        // void __thiscall StaticAutoGun::Damage(const DamageInfo* info), ret 0x4
        static void __fastcall DamageHook(std::uintptr_t turret, std::uintptr_t unused, std::uintptr_t damageInfo);
        // void __thiscall StaticAutoGun::Die(int), ret 0x4
        static void __fastcall DieHook(std::uintptr_t turret, std::uintptr_t unused, std::int32_t argument);

        static bool IsDead(std::uintptr_t turret);

        using ThinkFunction = void(__fastcall*)(std::uintptr_t, std::uintptr_t, float, std::uintptr_t);
        using DamageFunction = void(__fastcall*)(std::uintptr_t, std::uintptr_t, std::uintptr_t);
        using DieFunction = void(__fastcall*)(std::uintptr_t, std::uintptr_t, std::int32_t);
        static inline ThinkFunction originalThink = nullptr;
        static inline DamageFunction originalDamage = nullptr;
        static inline DieFunction originalDie = nullptr;

        // the controlled turrets' object ids, each until its turret leaves the object table
        static inline std::unordered_set<std::int32_t> controlled;
    };
}
