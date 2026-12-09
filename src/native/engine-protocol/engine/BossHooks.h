// BossHooks.h
//
// The game's bosses (its Monsters folder): r2m1's Boss02 (the walking ParisBoss) with its arm Boss02Arm, and Boss04
// (the UFO) with its drones Boss04Drone and its stations Boss04Station. Each takes the game's player vehicle as its
// target in its own update; the arm makes the loads it throws (BossMetalArmLoad), the UFO its drones.
//
// The updates of Boss02, Boss02Arm, Boss04 and Boss04Drone are patched once BossUpdateEvent has a listener: each
// raises it first. A listener names the target (the vehicle lent as the player's for that one update,
// PlayerVehicle::Loan) or blocks the boss's own logic: the object then runs only its base update - a physics
// object's ([physic-obj] update), the arm a part's ([vehicle-part] update) - so it neither moves, aims, fires nor
// makes anything.
//
// A part's PlayAction (VehiclePart function table +0x130) is patched once BossActionEvent has a listener: a boss's part
// (Boss02's platform and arm) raises it as it plays an action of its model. BossMetalArmLoad's Explode is patched once
// BossExplosionEvent has a listener: it raises it first. BossArm's turn is patched once BossArmTurnEvent has a
// listener: it raises it after each turn with the arm's new direction. Boss02's NextState and its arm's exploded load
// are patched once BossProgressEvent has a listener: each raises it after it with the boss's progress. Boss02's arm's
// update (the BossUpdateEvent patch) raises BossArmHoldEvent when the load it holds changed. PlayAction, ExplodeLoad,
// TurnArm, SetProgress and HoldLoad run them without the events.
//
// Obj::Damage (the damage of every boss object but the drone's and the station's) and the drone's and the station's
// own Damage are patched once BossDamageEvent has a listener: a boss object's damage raises it first, and a blocked
// one is not taken. ReplayDamage gives an object a damage through its own Damage (function table +0x8C) without
// the event.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class BossHooks
    {
    public:
        BossHooks() = delete;

        // Patches the four updates (BossUpdateEvent).
        static bool InstallUpdates(std::string& errorMessage);
        // Patches the three damages (BossDamageEvent).
        static bool InstallDamage(std::string& errorMessage);
        // Patches a part's PlayAction (BossActionEvent).
        static bool InstallActions(std::string& errorMessage);
        // Patches the load's Explode (BossExplosionEvent).
        static bool InstallExplosions(std::string& errorMessage);
        // Patches the arm's turn (BossArmTurnEvent).
        static bool InstallArmTurns(std::string& errorMessage);
        // Patches Boss02's NextState and its arm's exploded load (BossProgressEvent).
        static bool InstallProgress(std::string& errorMessage);
        // Patches Boss02's arm's update (BossArmHoldEvent), as InstallUpdates does.
        static bool InstallHolds(std::string& errorMessage);

        // One of the game's boss objects (a class of its Monsters folder).
        static bool IsBossObject(std::uintptr_t object);
        // The object's own Damage with this damage, no BossDamageEvent; false when it is no boss object.
        static bool ReplayDamage(std::uintptr_t object, const EngineProtocolBossDamage& damage);
        // The boss object's part in that slot plays the action, no BossActionEvent; false when it is no boss object or
        // has no such part.
        static bool PlayAction(std::uintptr_t object, const char* partName, std::int32_t action, bool force);
        // The load explodes, no BossExplosionEvent; false when it is no BossMetalArmLoad.
        static bool ExplodeLoad(std::uintptr_t load);
        // The boss object's arm (its BossArm part) faces direction at once through its own turn, no BossArmTurnEvent;
        // false when it is no boss object or has no arm.
        static bool TurnArm(std::uintptr_t object, const float* direction);
        // Boss02's state and its arm's exploded loads; false when it is no Boss02 or has no arm.
        static bool GetProgress(std::uintptr_t object, std::int32_t& state, std::int32_t& explodedLoads);
        // Puts them to these values, no BossProgressEvent; false when it is no Boss02 or has no arm.
        static bool SetProgress(std::uintptr_t object, std::int32_t state, std::int32_t explodedLoads);
        // The boss's arm holds the load (-1: none) and puts a held one at its hand (BossArm's own hold); false without an
        // arm or when the load is gone.
        static bool HoldLoad(std::uintptr_t object, std::int32_t loadId, float step);

    private:
        // void __thiscall Update(float step, void* context), ret 0x8
        using UpdateFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, float step,
                                                 std::uintptr_t context);
        // void __thiscall Damage(const DamageInfo* info), ret 0x4
        using DamageFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info);

        static void __fastcall Boss02Update(std::uintptr_t object, std::uintptr_t unused, float step, std::uintptr_t context);
        static void __fastcall Boss02ArmUpdate(std::uintptr_t object, std::uintptr_t unused, float step,
                                               std::uintptr_t context);
        static void __fastcall Boss04Update(std::uintptr_t object, std::uintptr_t unused, float step, std::uintptr_t context);
        static void __fastcall Boss04DroneUpdate(std::uintptr_t object, std::uintptr_t unused, float step,
                                                 std::uintptr_t context);
        // part: the object is a part (its base update is a part's)
        static void RunUpdate(UpdateFunction original, bool part, std::uintptr_t object, std::uintptr_t unused, float step,
                              std::uintptr_t context);

        // void __thiscall PlayAction(int action, bool force), ret 0x8 (force: a byte in a 4-byte slot)
        using PlayActionFunction = void(__fastcall*)(std::uintptr_t part, std::uintptr_t unused, std::int32_t action,
                                                     std::int32_t force);
        // void __thiscall Explode()
        using ExplodeFunction = void(__fastcall*)(std::uintptr_t load, std::uintptr_t unused);
        static void __fastcall PartPlayAction(std::uintptr_t part, std::uintptr_t unused, std::int32_t action,
                                              std::int32_t force);
        static void __fastcall LoadExplode(std::uintptr_t load, std::uintptr_t unused);
        // void __thiscall TurnTo(const Vector3* direction, float step), ret 0x8
        using TurnFunction = void(__fastcall*)(std::uintptr_t arm, std::uintptr_t unused, const float* direction, float step);
        static void __fastcall ArmTurn(std::uintptr_t arm, std::uintptr_t unused, const float* direction, float step);
        // The boss object a part belongs to (up its parents: a part may sit on another part); 0 when the top object is
        // no boss object.
        static std::uintptr_t FindBossOf(std::uintptr_t part);
        // The boss object's arm, its BossArm part from its own parts; 0: none.
        static std::uintptr_t FindArm(std::uintptr_t object);
        // void __thiscall NextState()
        using NextStateFunction = void(__fastcall*)(std::uintptr_t boss, std::uintptr_t unused);
        static void __fastcall Boss02NextState(std::uintptr_t boss, std::uintptr_t unused);
        // void __thiscall OnLoadExploded(const Message* message), ret 0x4
        using LoadExplodedFunction = void(__fastcall*)(std::uintptr_t arm, std::uintptr_t unused, std::uintptr_t message);
        static void __fastcall ArmLoadExploded(std::uintptr_t arm, std::uintptr_t unused, std::uintptr_t message);
        static void RaiseProgress(std::uintptr_t boss);
        static void RaiseHold(std::uintptr_t arm);

        static void __fastcall ObjectDamage(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info);
        static void __fastcall Boss04DroneDamage(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info);
        static void __fastcall Boss04StationDamage(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info);
        // false: a listener blocked it
        static bool RaiseDamage(std::uintptr_t object, std::uintptr_t info);

        static inline UpdateFunction originalBoss02Update = nullptr;
        static inline UpdateFunction originalBoss02ArmUpdate = nullptr;
        static inline UpdateFunction originalBoss04Update = nullptr;
        static inline UpdateFunction originalBoss04DroneUpdate = nullptr;
        static inline DamageFunction originalObjectDamage = nullptr;
        static inline DamageFunction originalBoss04DroneDamage = nullptr;
        static inline DamageFunction originalBoss04StationDamage = nullptr;
        static inline PlayActionFunction originalPartPlayAction = nullptr;
        static inline ExplodeFunction originalLoadExplode = nullptr;
        static inline TurnFunction originalArmTurn = nullptr;
        static inline NextStateFunction originalBoss02NextState = nullptr;
        static inline LoadExplodedFunction originalArmLoadExploded = nullptr;
        // the object whose ReplayDamage runs (0: none): its own damage raises no event
        static inline thread_local std::uintptr_t replayedObject = 0;
    };
}
