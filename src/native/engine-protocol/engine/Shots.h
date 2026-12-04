// Shots.h
//
// A BulletLauncher's shot ([gun] bullet-launcher-shoot): the bullet is a ray from the gun's muzzle
// along its barrel turned by the spread, whose hit is the ray's contact in the collision pass: the shot
// puts the bullet's own space into its shooter's, so the ray meets the world through the near callback's
// collide of the shooter's space with what it touches ([hooks] near-callback-collide-call).
//  - GunShotEvent tells every such shot (the gun, its muzzle and its direction with the spread)
//    from the shot's own calls ([hooks] shot-muzzle-call, shot-cone-call).
//  - Fire makes a gun shoot once through its own TryShoot with a given muzzle and direction (the
//    calls answer them, the spread's with the angle 0: the direction given is the shot's own, its
//    spread already in it), and can test its ray against vehicles as
//    they were at an earlier moment, without moving any of them: before the collision pass's collide
//    ([hooks] collision-pass-space-collide-call) the bullet's space is collided with the physics space
//    once, its ray's pairs held back ([hooks] collision-near-callback; the shooter's own truck left out,
//    as the game never pairs the ray with it), and the pass meets that ray no more; then the ray is tried
//    against every part and wheel of each such
//    vehicle placed where it would be relative to the vehicle then (the vehicle's motion since undone
//    on the ray, not on the vehicle), and against everything else it touched where it is; the nearest
//    contact goes through the game's own near callback (its contact, its dispatch to the shell's
//    hit handler: damage, sparks, the kill's source) with the ray placed for it.
// The launchers whose shell flies ([gun] rocket-launcher-shoot, plasma-bunch-launcher-shoot,
// mortar-shoot, mine-pusher-shoot) have no ray and no spread: their shell starts at the muzzle along
// the barrel and finds its hit by flying.
//  - GunShotEvent tells each of their shots after their TryShoot ([hooks] gun-try-shoot) shot it, with
//    the muzzle and direction its shot took and a rocket's target ([gun] target-object).
//  - Fire gives their shot its muzzle and direction through the shot's own calls ([hooks]
//    rocket-shot-muzzle-call .. mine-shot-direction-call); a MinePusher on a truck places its mine
//    behind the truck, not at its muzzle, so there the truck's position is moved by the given
//    muzzle's offset from the gun's own.
// Game thread.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace Engine
{
    class Shots
    {
    public:
        Shots() = delete;

        static bool Install(std::string& errorMessage);  // GunShotEvent (also for Fire)

        // One shot of that BulletLauncher, or launcher whose shell flies, through its TryShoot (its
        // ammunition and charge as the game counts them; the firing rate's wait is waived: the caller
        // paces the shots) from muzzle along direction (before the spread). targets (a
        // BulletLauncher's): vehicles to hit as they were then (their position and rotation at that
        // moment), none: as they are. False: no such gun, it cannot shoot (empty, recharging), or not
        // in this game build (logged).
        static bool Fire(int gunObjectId, const float* muzzle, const float* direction,
                         const EngineProtocolShotRewindTarget* targets, int count);
        // The gun's muzzle and its barrel's direction (where its next shot leaves from, before the
        // spread). False: no such gun.
        static bool GetMuzzle(int gunObjectId, float* muzzle, float* direction);
        // The index-th gun of a CompoundGun (in the order GunShotEvent counts them), or the gun
        // itself for index 0 of a plain gun; -1: none.
        static int GetMember(int gunObjectId, int index);
        // The gun's target object (a rocket's, [gun] set-target-object; -1: none). False: no such gun.
        static bool SetTargetObject(int gunObjectId, int targetObjectId);
        // How long the player's cursor must rest on a vehicle for the rocket lock to take it (seconds,
        // globalproperties.xml LockTimeout); -1 when this game build does not tell it.
        static float GetLockTimeout();

    private:
        struct Target
        {
            std::int32_t vehicleId = -1;
            float position[3]{};
            float rotation[4]{};  // x, y, z, w
        };
        // a Fire's shot until its collision pass
        struct Pending
        {
            std::uintptr_t bullet = 0;  // its pointer is good only while FindObject(bulletId) gives it
            int bulletId = -1;
            int gunId = -1;
            int shooterId = -1;         // the gun's vehicle: the game never pairs its ray with it
            std::uintptr_t ray = 0;     // its geom, as the pass names it once a pair of it was met
            float start[3]{};
            float direction[3]{};    // after the spread
            std::vector<Target> targets;
            std::vector<std::uintptr_t> touched;  // the geoms its ray's pairs met in the pass
        };

        using PointFunction = float*(__fastcall*)(std::uintptr_t gun, std::uintptr_t unused, float* out);
        using BoolFunction = bool(__fastcall*)(std::uintptr_t gun, std::uintptr_t unused);
        using ConeFunction = float*(__fastcall*)(float* out, const float* direction, float angle);
        using RayLengthFunction = void(__fastcall*)(std::uintptr_t bullet, std::uintptr_t unused, float length);
        using CollideTwoFunction = void(__fastcall*)(std::uintptr_t first, std::uintptr_t second, std::uintptr_t data,
                                                     std::uintptr_t callback);
        using SpaceCollideFunction = void(__fastcall*)(std::uintptr_t space, std::uintptr_t data, std::uintptr_t callback);
        // a tested Fire's bullet: the pass meets its ray no more while it lives
        struct Tested
        {
            std::uintptr_t bullet = 0;
            int bulletId = -1;
            std::uintptr_t space = 0;  // its own space
        };
        using NearCallbackFunction = void(__fastcall*)(std::uintptr_t data, std::uintptr_t geomA, std::uintptr_t geomB);

        static float* __fastcall MuzzleCall(std::uintptr_t gun, std::uintptr_t unused, float* out);
        static float* __fastcall DirectionCall(std::uintptr_t gun, std::uintptr_t unused, float* out);
        static float* __fastcall ConeCall(float* out, const float* direction, float angle);
        static void __fastcall RayLengthCall(std::uintptr_t bullet, std::uintptr_t unused, float length);
        static void __fastcall PassCollideCall(std::uintptr_t space, std::uintptr_t data, std::uintptr_t callback);
        static void __fastcall SpaceCollideCall(std::uintptr_t first, std::uintptr_t second, std::uintptr_t data,
                                                std::uintptr_t callback);
        static void __fastcall NearCallback(std::uintptr_t data, std::uintptr_t geomA, std::uintptr_t geomB);
        static bool __fastcall TryShootCall(std::uintptr_t gun, std::uintptr_t unused);
        static float* __fastcall MinePositionCall(std::uintptr_t vehicle, std::uintptr_t unused, float* out);

        // a launcher whose shell flies: its function table's shot is one of theirs
        static bool IsProjectileLauncher(std::uintptr_t gun);
        static void DispatchShot(std::uintptr_t gun, const float* muzzle, const float* direction, bool byApi);

        static bool InstallCollisions(std::string& errorMessage);
        static bool InstallProjectiles(std::string& errorMessage);
        static void Resolve(Pending& pending, std::uintptr_t first, std::uintptr_t second, std::uintptr_t collideData,
                            std::uintptr_t callback);
        // tells a shot whose bullet went without its pass
        static void DropGone();
        static bool IsBulletLive(std::uintptr_t bullet, int bulletId);
        // the nearest contact of the ray (placed from start) with the geom: its distance, or < 0: none
        static float NearestContact(std::uintptr_t ray, std::uintptr_t geom, const float* start);
        static void PlaceRay(std::uintptr_t bullet, const float* start, const float* direction);
        static std::uintptr_t GetRayGeom(std::uintptr_t bullet);
        static std::uintptr_t GetGeomVehicle(std::uintptr_t geom);
        static std::set<std::uintptr_t> CollectGeomObjects(std::uintptr_t vehicle);
        // the CompoundGun the gun is a member of (0: none) and its index there
        static std::uintptr_t FindCompound(std::uintptr_t gun, int& index);

        static inline PointFunction originalMuzzle = nullptr;
        static inline PointFunction originalDirection = nullptr;
        static inline ConeFunction originalCone = nullptr;
        static inline RayLengthFunction originalRayLength = nullptr;
        static inline CollideTwoFunction originalCollideTwo = nullptr;
        static inline SpaceCollideFunction originalSpaceCollide = nullptr;
        static inline NearCallbackFunction originalNearCallback = nullptr;
        static inline BoolFunction originalTryShoot = nullptr;
        static inline PointFunction originalVehiclePosition = nullptr;
        static inline PointFunction projectileCalls[7]{};  // the launchers' muzzle and direction calls (InstallProjectiles)
        static inline bool collisionsInstalled = false;

        // Fire's shot while its TryShoot runs
        static inline bool firing = false;
        static inline std::uintptr_t firingGun = 0;
        static inline float firingMuzzle[3]{};
        static inline float firingDirection[3]{};
        static inline float firingSpread[3]{};  // the direction after the spread
        static inline std::vector<Target> firingTargets;
        // while a Fire's ray is collided: its pairs are collected, not hit
        static inline Pending* collidePending = nullptr;
        static inline std::uintptr_t collideGeom = 0;  // the collided bullet's own space
        static inline std::vector<std::uintptr_t>* collideTouched = nullptr;
        static inline float shootingMuzzle[3]{};  // the shot's, for GunShotEvent at its cone call
        static inline std::uintptr_t shootingGun = 0;  // the gun whose shot runs (its muzzle call)
        static inline std::uintptr_t projectileGun = 0;  // the launcher whose shell flies, while its TryShoot runs

        static inline std::vector<Pending> pendings;
        static inline std::vector<Tested> tested;
    };
}
