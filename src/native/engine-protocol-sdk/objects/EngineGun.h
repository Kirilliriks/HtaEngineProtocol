// EngineGun.h
//
// A gun mounted on a vehicle (engine class "Gun" and its subclasses: BulletLauncher,
// RocketLauncher, Mortar, ..., also gadgets such as TurboAccelerationPusher - nitro - and
// MinePusher). Used through a pointer, see EngineObject.

#pragma once

#include "EngineProtocolApi.h"
#include "math/MathTypes.h"
#include "objects/EngineObject.h"

class EngineGun : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::Gun;

    // The gun with this id; null when there is none or it is not a gun.
    static EngineGun* Find(int objectId) { return FindAs<EngineGun>(objectId); }

    // The gun is shooting: set while its owner holds the trigger (the player's fire button or
    // SetFiring) and the gun can fire (ammunition, not reloading).
    bool IsFiring() const;

    // Seconds since its last shot (also catches a tap shorter than a tick), and a new value: a shot
    // needs at least 60 / GetFiringRate(); SetFiring's shot sets it to 0.
    float GetSecondsSinceLastShot() const;
    void SetSecondsSinceLastShot(float seconds);

    // Its rate of fire, rounds per minute (its prototype's).
    float GetFiringRate() const;

    // What the player's fire button does every frame while held: SetFiring(true) shoots once
    // when the gun is ready (rate of fire, ammunition, reloading), false stops. The game shoots
    // nowhere else: a gun fires at most once per call, and the time past its interval is dropped.
    // Calls the engine's own function, so only from the game thread. False when it did not shoot.
    bool SetFiring(bool firing);

    // Turns it towards the point by as much as it turns in step seconds, as its owner's aiming
    // does every frame (Gun::SetTarget: the yaw and pitch computed from the point, the gun and its
    // barrel turned; GunTargetEvent). Calls the engine's own function: only from the game thread.
    void SetTarget(const Vector3& point, float step);

    // Its ammunition: shells left in the current charge (magazine) and for the next charges.
    int GetShellsInCharge() const;
    int GetShellsInPool() const;

    // Sets them (the charge clamped to 0 .. a full charge, the pool to 0 or more), as the game's
    // own Lua setters do; the gun reloads from the pool by itself.
    void SetShellsInCharge(int shells);
    void SetShellsInPool(int shells);

    // A full charge, and the pool a full gun of its kind has (its prototype's: what a workshop's
    // recharge fills it to).
    int GetChargeSize() const;
    int GetFullShellsInPool() const;

    // Recharging: no shot until its recharging time has passed, then the charge fills from the pool.
    bool IsRecharging() const;
    // While it recharges, the seconds recharged so far (its save's CurrentReChargingTime): it is ready once they pass
    // its recharging time. Set: another game's progress of the same recharge taken over.
    float GetRechargedSeconds() const;
    void SetRechargedSeconds(float seconds);

    // Reloads it as the player's reload key does (the engine's own: it starts recharging unless
    // its charge is full, it recharges already or its pool is empty), without GunReloadEvent.
    // True when it recharges now or its charge is full. Game thread.
    bool Reload();

    // Stops its recharging: ready again with the shells its charge has (the time recharged is lost).
    void CancelRecharging();

    // One shot through the game's own TryShoot from muzzle along direction (no spread is added) of
    // a BulletLauncher, its ray hitting the targets as they were (EngineProtocolShotRewindTarget: a
    // vehicle's position and rotation then; none: as they are), or of a launcher whose shell flies
    // (GunShotEvent; no targets). The firing rate's wait is waived. False: neither, or it cannot
    // shoot now (empty, recharging). GunShotEvent tells it with byApi 1. Game thread.
    bool FireShot(const Vector3& muzzle, const Vector3& direction, const EngineProtocolShotRewindTarget* targets,
                  int count);
    // The target its next rocket steers toward (GunShotEvent's targetObjectId; -1: none), set as the
    // player's fire sets it. Game thread.
    bool SetTargetObject(int targetObjectId);
    // Where its next shot leaves from and its barrel's direction (before the spread).
    bool GetMuzzle(Vector3& muzzle, Vector3& direction) const;
    // A CompoundGun's index-th gun (GunShotEvent's memberIndex), the gun itself for index 0 of a
    // plain gun; null: none.
    EngineGun* GetMember(int index) const;
};
