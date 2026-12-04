// Shots.cpp

#include "engine/Shots.h"
#include "engine/VehicleHooks.h"

#include "engine/ObjContainerHooks.h"
#include "engine/PhysicObjHooks.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "truxx/Server/Objects/Guns/CompoundGunNode.h"
#include "truxx/Server/Objects/VehiclePartNode.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Guns/Bullet.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/PhysicBodies/Geoms/Geom.h"
#include "truxx/engine/ode/sources/collision_kernel.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Guns/Gun.h"
#include "truxx/Server/Objects/Guns/CompoundGun.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

namespace Engine
{
    namespace
    {
        constexpr int MaximumContacts = 32;   // as the near callback asks
        constexpr int ContactStride = 0x68;   // the game's contact

        using CollideFunction = int(__fastcall*)(std::uintptr_t geomA, std::uintptr_t geomB, int flags, void* contacts,
                                                 int stride);

        // A vehicle the test may read (its parts, wheels and place), else 0: it is one, Remove has not run and it has
        // its body - GetPosition / GetRotation read the body without a check, and a vehicle hidden (inside a town)
        // or being removed has none.
        std::uintptr_t FindTestedVehicle(int vehicleId)
        {
            const std::uintptr_t vehicle = vehicleId >= 0 ? ObjContainerHooks::FindObject(vehicleId) : 0;
            return vehicle != 0 && EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) &&
                           (hta::Vehicle::At(vehicle)->flags & hta::Obj::RemovedFlag) == 0 &&
                           PhysicObjHooks::HasBody(vehicle)
                       ? vehicle
                       : 0;
        }

        // v turned by the unit quaternion q (x, y, z, w); conjugate: by its inverse
        void Rotate(const float* q, const float* v, float* out, bool conjugate)
        {
            const float x = conjugate ? -q[0] : q[0];
            const float y = conjugate ? -q[1] : q[1];
            const float z = conjugate ? -q[2] : q[2];
            const float w = q[3];
            // t = 2 * cross(q.xyz, v); out = v + w * t + cross(q.xyz, t)
            const float tx = 2.0f * (y * v[2] - z * v[1]);
            const float ty = 2.0f * (z * v[0] - x * v[2]);
            const float tz = 2.0f * (x * v[1] - y * v[0]);
            out[0] = v[0] + w * tx + (y * tz - z * ty);
            out[1] = v[1] + w * ty + (z * tx - x * tz);
            out[2] = v[2] + w * tz + (x * ty - y * tx);
        }
    }

    bool Shots::Install(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        return (originalMuzzle != nullptr ||
                CodePatcher::InstallCall(data.hooks.shotMuzzleCall, &MuzzleCall, originalMuzzle, errorMessage)) &&
               (originalDirection != nullptr ||
                CodePatcher::InstallCall(data.hooks.shotDirectionCall, &DirectionCall, originalDirection, errorMessage)) &&
               (originalCone != nullptr ||
                CodePatcher::InstallCall(data.hooks.shotConeCall, &ConeCall, originalCone, errorMessage)) &&
               (originalRayLength != nullptr ||
                CodePatcher::InstallCall(data.hooks.shotRayLengthCall, &RayLengthCall, originalRayLength, errorMessage)) &&
               InstallProjectiles(errorMessage);
    }

    bool Shots::InstallProjectiles(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        if (originalTryShoot != nullptr)
        {
            return true;
        }
        if (data.shots.shootFunction == 0)
        {
            errorMessage = "the launchers' shots are not in this game build";
            return false;
        }
        // Their muzzle and direction calls go to the same engine functions as the BulletLauncher's,
        // which MuzzleCall and DirectionCall call; each site keeps its own record of its call, as
        // InstallCall skips a site whose record is set.
        const Protocol::Hooks& hooks = data.hooks;
        PointFunction* const record = projectileCalls;
        return CodePatcher::InstallCall(hooks.rocketShotMuzzleCall, &MuzzleCall, record[0], errorMessage) &&
               CodePatcher::InstallCall(hooks.rocketShotDirectionCall, &DirectionCall, record[1], errorMessage) &&
               CodePatcher::InstallCall(hooks.plasmaShotMuzzleCall, &MuzzleCall, record[2], errorMessage) &&
               CodePatcher::InstallCall(hooks.plasmaShotDirectionCall, &DirectionCall, record[3], errorMessage) &&
               CodePatcher::InstallCall(hooks.mortarShotMuzzleCall, &MuzzleCall, record[4], errorMessage) &&
               CodePatcher::InstallCall(hooks.mortarShotDirectionCall, &DirectionCall, record[5], errorMessage) &&
               CodePatcher::InstallCall(hooks.mineShotDirectionCall, &DirectionCall, record[6], errorMessage) &&
               CodePatcher::InstallCall(hooks.mineShotPositionCall, &MinePositionCall, originalVehiclePosition, errorMessage) &&
               CodePatcher::Install(hooks.gunTryShoot, &TryShootCall, originalTryShoot, errorMessage);
    }

    bool Shots::InstallCollisions(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        if (collisionsInstalled)
        {
            return true;
        }
        if (data.shots.geomCollide == 0)
        {
            errorMessage = "the physics' geoms are not in this game build";
            return false;
        }
        collisionsInstalled =
            CodePatcher::InstallCall(data.hooks.collisionPassSpaceCollideCall, &PassCollideCall, originalSpaceCollide,
                                     errorMessage) &&
            CodePatcher::InstallCall(data.hooks.nearCallbackCollideCall, &SpaceCollideCall, originalCollideTwo, errorMessage) &&
            CodePatcher::Install(data.hooks.collisionNearCallback, &NearCallback, originalNearCallback, errorMessage);
        return collisionsInstalled;
    }

    // The shot's start: the gun's own muzzle, or Fire's.
    float* __fastcall Shots::MuzzleCall(std::uintptr_t gun, std::uintptr_t unused, float* out)
    {
        float* const result = originalMuzzle(gun, unused, out);
        shootingGun = gun;
        if (firing && gun == firingGun)
        {
            std::memcpy(out, firingMuzzle, sizeof(firingMuzzle));
        }
        std::memcpy(shootingMuzzle, out, sizeof(shootingMuzzle));
        return result;
    }

    float* __fastcall Shots::DirectionCall(std::uintptr_t gun, std::uintptr_t unused, float* out)
    {
        float* const result = originalDirection(gun, unused, out);
        if (firing && gun == firingGun)
        {
            std::memcpy(out, firingDirection, sizeof(firingDirection));
        }
        return result;
    }

    // The shot's direction. Fire's already holds the spread of the game that shot it: a second roll
    // here could miss what that game hit, so its angle is 0. Every shot is told here, its bullet
    // about to be pointed along what this returns.
    float* __fastcall Shots::ConeCall(float* out, const float* direction, float angle)
    {
        const bool byApi = firing && shootingGun == firingGun;
        float* const result = originalCone(out, direction, byApi ? 0.0f : angle);
        if (byApi)
        {
            std::memcpy(firingSpread, result, sizeof(firingSpread));
        }
        DispatchShot(shootingGun, shootingMuzzle, result, byApi);
        return result;
    }

    void Shots::DispatchShot(std::uintptr_t gun, const float* muzzle, const float* direction, bool byApi)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_GunShot))
        {
            return;
        }
        EngineProtocolGunShotEvent event{};
        event.gunObjectId = EngineObject::At(gun)->GetId();
        int member = 0;
        const std::uintptr_t compound = FindCompound(gun, member);
        event.weaponObjectId = compound != 0 ? EngineObject::At(compound)->GetId() : event.gunObjectId;
        event.memberIndex = member;
        const std::uintptr_t vehicle = VehicleHooks::FindOwnerVehicle(gun);
        event.vehicleObjectId = vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1;
        std::memcpy(event.muzzle, muzzle, sizeof(event.muzzle));
        std::memcpy(event.direction, direction, sizeof(event.direction));
        event.byApi = byApi ? 1 : 0;
        // only a RocketLauncher's shot gives its shell the gun's target ([gun] rocket-launcher-shoot)
        event.targetObjectId = EngineObject::At(gun)->IsKindOf(EngineClasses::RocketLauncher)
                                   ? hta::Gun::At(gun)->targetObject
                                   : -1;
        EventDispatcher::Dispatch(EngineProtocolEvent_GunShot, &event);
    }

    bool Shots::IsProjectileLauncher(std::uintptr_t gun)
    {
        const Protocol::Shots& data = Protocol::Get().shots;
        const auto shoot = reinterpret_cast<std::uintptr_t>(
            EngineTypes::Virtual<const void*>(reinterpret_cast<const void*>(gun), data.shootFunction));
        return shoot != 0 && (shoot == data.rocketLauncherShoot || shoot == data.plasmaBunchLauncherShoot ||
                              shoot == data.mortarShoot || shoot == data.minePusherShoot);
    }

    // Every gun's TryShoot. A launcher whose shell flies: its shot is told once TryShoot shot it, with
    // the muzzle and direction read before - TryShoot turns to the next barrel after the shot, and the
    // shot reads the same two of the current one (Fire's: the given ones, which the shot's calls answer).
    bool __fastcall Shots::TryShootCall(std::uintptr_t gun, std::uintptr_t unused)
    {
        if (!IsProjectileLauncher(gun))
        {
            return originalTryShoot(gun, unused);
        }
        const bool byApi = firing && gun == firingGun;
        const bool told = EventDispatcher::HasListeners(EngineProtocolEvent_GunShot);
        alignas(16) float muzzle[4]{};  // the engine writes 4 floats
        alignas(16) float direction[4]{};
        if (byApi)
        {
            std::memcpy(muzzle, firingMuzzle, sizeof(firingMuzzle));
            std::memcpy(direction, firingDirection, sizeof(firingDirection));
        }
        else if (told)
        {
            hta::Gun::At(gun)->GetMuzzlePoint(muzzle);
            hta::Gun::At(gun)->GetBarrelDirection(direction);
        }
        const std::uintptr_t outer = projectileGun;
        projectileGun = gun;
        const bool shot = originalTryShoot(gun, unused);
        projectileGun = outer;
        if (shot && told)
        {
            DispatchShot(gun, muzzle, direction, byApi);
        }
        return shot;
    }

    // A MinePusher's truck position, behind which its shot places the mine. Fire's shot: moved by the
    // given muzzle's offset from the gun's own, so the mine lies where the game that fired the given
    // shot placed its own (the same truck there, turned about the same way).
    float* __fastcall Shots::MinePositionCall(std::uintptr_t vehicle, std::uintptr_t unused, float* out)
    {
        float* const result = originalVehiclePosition(vehicle, unused, out);
        if (firing && projectileGun != 0 && projectileGun == firingGun)
        {
            alignas(16) float own[4]{};
            hta::Gun::At(projectileGun)->GetMuzzlePoint(own);
            for (int axis = 0; axis < 3; ++axis)
            {
                result[axis] += firingMuzzle[axis] - own[axis];
            }
        }
        return result;
    }

    float Shots::GetLockTimeout()
    {
        return hta::Vehicle::LockTimeout();
    }

    bool Shots::SetTargetObject(int gunObjectId, int targetObjectId)
    {
        const std::uintptr_t gun = ObjContainerHooks::FindObject(gunObjectId);
        if (gun == 0 || !EngineObject::At(gun)->IsKindOf(EngineClasses::Gun))
        {
            return false;
        }
        hta::Gun::At(gun)->SetTargetObject(targetObjectId);
        return true;
    }

    // The bullet is placed and pointed: Fire's goes to the collision pass with its targets.
    void __fastcall Shots::RayLengthCall(std::uintptr_t bullet, std::uintptr_t unused, float length)
    {
        originalRayLength(bullet, unused, length);
        if (!firing || shootingGun != firingGun || firingTargets.empty())
        {
            return;
        }
        Pending pending;
        pending.bullet = bullet;
        pending.bulletId = EngineObject::At(bullet)->GetId();
        pending.gunId = EngineObject::At(firingGun)->GetId();
        const std::uintptr_t shooter = VehicleHooks::FindOwnerVehicle(firingGun);
        pending.shooterId = shooter != 0 ? EngineObject::At(shooter)->GetId() : -1;
        pending.ray = GetRayGeom(bullet);
        if (pending.ray == 0)
        {
            Log::Write("shots: the bullet's ray is not known: hits as they are");
            return;
        }
        std::memcpy(pending.start, firingMuzzle, sizeof(pending.start));
        std::memcpy(pending.direction, firingSpread, sizeof(pending.direction));
        pending.targets = firingTargets;
        pendings.push_back(std::move(pending));
    }

    // A shot's bullet removed before the collision pass came to it (its level ended, ...).
    void Shots::DropGone()
    {
        // told once they are out of pendings: a listener may fire another shot, which adds to it
        std::vector<int> goneGuns;
        std::erase_if(pendings,
                      [&goneGuns](const Pending& pending)
                      {
                          if (IsBulletLive(pending.bullet, pending.bulletId))
                          {
                              return false;
                          }
                          goneGuns.push_back(pending.gunId);
                          return true;
                      });
        for (const int gunId : goneGuns)
        {
            EngineProtocolGunShotResolvedEvent event{gunId, 0, -1, 0.0f, -1};
            EventDispatcher::Dispatch(EngineProtocolEvent_GunShotResolved, &event);
        }
    }

    // A bullet the pass may still meet: found, Remove not run, its body there (the near callback's ray getter reads
    // the body of a bullet it meets; that a removed one's can be gone while the object is still found is a guess (?)).
    bool Shots::IsBulletLive(std::uintptr_t bullet, int bulletId)
    {
        if (ObjContainerHooks::FindObject(bulletId) != bullet)
        {
            return false;
        }
        const hta::Bullet& game = *hta::Bullet::At(bullet);
        return (game.flags & hta::Obj::RemovedFlag) == 0 && game.body != nullptr;
    }

    // The collision pass's collide of the physics space. Each Fire's ray is tested first, before the pass walks the
    // spaces: Resolve moves the ray, and a moved geom re-links its space in its parent's list, which the walk would be
    // going through. Then the pass as ever, without the tested rays (SpaceCollideCall).
    void __fastcall Shots::PassCollideCall(std::uintptr_t space, std::uintptr_t data, std::uintptr_t callback)
    {
        DropGone();
        std::erase_if(tested, [](const Tested& shot) { return ObjContainerHooks::FindObject(shot.bulletId) != shot.bullet; });
        std::vector<Pending> testing = std::exchange(pendings, {});
        for (Pending& pending : testing)
        {
            const auto bulletSpace = reinterpret_cast<std::uintptr_t>(hta::PhysicObj::At(pending.bullet)->space);
            if (bulletSpace == 0 || hta::dxGeom::At(bulletSpace)->space == nullptr)
            {
                pendings.push_back(std::move(pending));  // not in the world's spaces (yet): the pass would not meet it
                continue;
            }
            tested.push_back({pending.bullet, pending.bulletId, bulletSpace});
            collideGeom = bulletSpace;
            collidePending = &pending;
            collideTouched = &pending.touched;
            originalCollideTwo(space, bulletSpace, data, callback);
            collidePending = nullptr;
            Resolve(pending, space, bulletSpace, data, callback);
        }
        originalSpaceCollide(space, data, callback);
    }

    // The near callback's collide of a pair it met of which one is a space. A ray bullet's own space lies in its
    // shooter's, so the pass meets a ray only here, once for each space its shooter's touches: a tested Fire's ray
    // meets nothing more (Resolve gave it its hit).
    void __fastcall Shots::SpaceCollideCall(std::uintptr_t first, std::uintptr_t second, std::uintptr_t data,
                                            std::uintptr_t callback)
    {
        if (collidePending == nullptr &&
            std::ranges::any_of(tested, [first, second](const Tested& shot) { return shot.space == first || shot.space == second; }))
        {
            return;
        }
        originalCollideTwo(first, second, data, callback);
    }

    // A Fire's ray: its pairs wait for Resolve (the rest as ever).
    void __fastcall Shots::NearCallback(std::uintptr_t data, std::uintptr_t geomA, std::uintptr_t geomB)
    {
        // the game's near callback returns at once from a pair with a disabled geom, before it asks the geoms'
        // objects (whether a disabled one's can be gone is not known (?)): the test takes none either
        if (collidePending != nullptr && hta::dxGeom::At(geomA)->IsEnabled() && hta::dxGeom::At(geomB)->IsEnabled())
        {
            // the ray is a geom in the bullet's own space; a pair with that space itself goes on down to it
            const auto isRay = [](std::uintptr_t geom)
            { return reinterpret_cast<std::uintptr_t>(hta::dxGeom::At(geom)->space) == collideGeom; };
            // the bullet's own: its ray, its space and the spaces holding that (its shooter's). The test collides the
            // bullet's space with the physics space, which holds it; the game's pass never pairs a space with one
            // holding it, so a pair of two of these (the shooter's space with the bullet's, the ray with itself) is
            // none of the game's and goes nowhere.
            const auto isBullets = [&isRay](std::uintptr_t geom)
            {
                for (std::uintptr_t space = collideGeom; space != 0;
                     space = reinterpret_cast<std::uintptr_t>(hta::dxGeom::At(space)->space))
                {
                    if (space == geom)
                    {
                        return true;
                    }
                }
                return isRay(geom);
            };
            if (isBullets(geomA) && isBullets(geomB))
            {
                return;
            }
            const bool rayFirst = isRay(geomA);
            // a space the ray meets (another truck's) the near callback collides on down to its geoms, which come back here
            if ((rayFirst || isRay(geomB)) && hta::dxGeom::At(rayFirst ? geomB : geomA)->IsSpace() == 0)
            {
                collidePending->ray = rayFirst ? geomA : geomB;
                collideTouched->push_back(rayFirst ? geomB : geomA);
                return;
            }
        }
        originalNearCallback(data, geomA, geomB);
    }

    // The nearest of: what the ray touched where it is (the targets' geoms left out), and each
    // target's parts and wheels with the ray where it would be relative to the target then. The
    // vehicle's part tree holds neither its wheels (a shell hits them through the same handler,
    // the damage on the vehicle) nor a part's other geoms, so colliding the ray again where it is placed
    // finds what it meets there. The bullet is alive here: the collision pass has not met it yet. The shooter's own
    // truck is no candidate: its space holds the bullet's, and the game never pairs a space with what it holds.
    void Shots::Resolve(Pending& pending, std::uintptr_t first, std::uintptr_t second, std::uintptr_t collideData,
                        std::uintptr_t callback)
    {
        float bestDistance = std::numeric_limits<float>::max();
        std::uintptr_t bestGeom = 0;
        float bestStart[3]{};
        float bestDirection[3]{};
        const auto consider = [&](std::uintptr_t geom, const float* start, const float* direction)
        {
            const float distance = NearestContact(pending.ray, geom, start);
            if (distance >= 0.0f && distance < bestDistance)
            {
                bestDistance = distance;
                bestGeom = geom;
                std::memcpy(bestStart, start, sizeof(bestStart));
                std::memcpy(bestDirection, direction, sizeof(bestDirection));
            }
        };
        int targetGeoms = 0;
        std::vector<std::uintptr_t> targetVehicles;
        std::vector<std::set<std::uintptr_t>> targetObjects;
        for (const Target& target : pending.targets)
        {
            const std::uintptr_t vehicle = FindTestedVehicle(target.vehicleId);
            targetVehicles.push_back(vehicle);
            targetObjects.push_back(vehicle != 0 ? CollectGeomObjects(vehicle) : std::set<std::uintptr_t>());
        }
        const std::uintptr_t shooter = FindTestedVehicle(pending.shooterId);
        const std::set<std::uintptr_t> shooterObjects = shooter != 0 ? CollectGeomObjects(shooter) : std::set<std::uintptr_t>();
        // the target a geom is of (its index), by its object: -1, none of them
        const auto targetOf = [&targetObjects](std::uintptr_t geom)
        {
            const auto object = reinterpret_cast<std::uintptr_t>(hta::dxGeom::At(geom)->data);
            for (std::size_t index = 0; index < targetObjects.size(); ++index)
            {
                if (targetObjects[index].contains(object))
                {
                    return static_cast<int>(index);
                }
            }
            return -1;
        };
        for (const std::uintptr_t geom : pending.touched)
        {
            if (!shooterObjects.contains(reinterpret_cast<std::uintptr_t>(hta::dxGeom::At(geom)->data)) && targetOf(geom) < 0)
            {
                consider(geom, pending.start, pending.direction);
            }
        }
        for (std::size_t index = 0; index < pending.targets.size(); ++index)
        {
            const std::uintptr_t vehicle = targetVehicles[index];
            if (vehicle == 0)
            {
                continue;
            }
            const Target& target = pending.targets[index];
            alignas(16) float position[4]{};  // the engine writes 4 floats
            alignas(16) float rotation[4]{};
            hta::PhysicObj::At(vehicle)->GetPosition(position);
            hta::PhysicObj::At(vehicle)->GetRotation(rotation);
            // the ray relative to the vehicle then, placed on the vehicle now
            float local[3]{};
            const float offset[3]{pending.start[0] - target.position[0], pending.start[1] - target.position[1],
                                  pending.start[2] - target.position[2]};
            Rotate(target.rotation, offset, local, true);
            float start[3]{};
            Rotate(rotation, local, start, false);
            start[0] += position[0];
            start[1] += position[1];
            start[2] += position[2];
            float localDirection[3]{};
            Rotate(target.rotation, pending.direction, localDirection, true);
            float direction[3]{};
            Rotate(rotation, localDirection, direction, false);
            PlaceRay(pending.bullet, start, direction);
            hta::ForEachObject(hta::Vehicle::At(vehicle)->parts, hta::MaximumParts, [&](std::uintptr_t part)
                                      {
                                          hta::Geom* const* const geoms = hta::VehiclePart::At(part)->geoms;
                                          const hta::Geom* const first = geoms != nullptr ? geoms[0] : nullptr;
                                          const auto geom = first != nullptr ? reinterpret_cast<std::uintptr_t>(first->handle) : 0;
                                          if (geom != 0)
                                          {
                                              consider(geom, start, direction);
                                          }
                                      });
            std::vector<std::uintptr_t> met;
            collidePending = &pending;
            collideTouched = &met;
            originalCollideTwo(first, second, collideData, callback);
            collidePending = nullptr;
            for (const std::uintptr_t geom : met)
            {
                if (targetOf(geom) == static_cast<int>(index))
                {
                    ++targetGeoms;
                    consider(geom, start, direction);
                }
            }
        }
        const int hitTarget = bestGeom != 0 ? targetOf(bestGeom) : -1;
        const std::uintptr_t hitVehicle = hitTarget >= 0 ? targetVehicles[static_cast<std::size_t>(hitTarget)]
                                          : bestGeom != 0 ? GetGeomVehicle(bestGeom) : 0;
        if (bestGeom != 0)
        {
            PlaceRay(pending.bullet, bestStart, bestDirection);
            // the ray first, as the game's own pairs of a ray come: after a contact the near callback takes the
            // bullet's ray (0x007C1A20) from the pair's first object whenever that is not 0, a bullet or not
            originalNearCallback(collideData, pending.ray, bestGeom);
        }
        else
        {
            PlaceRay(pending.bullet, pending.start, pending.direction);
        }
        if (EventDispatcher::HasListeners(EngineProtocolEvent_GunShotResolved))
        {
            EngineProtocolGunShotResolvedEvent event{pending.gunId, bestGeom != 0 ? 1 : 0,
                                                     hitVehicle != 0 ? EngineObject::At(hitVehicle)->GetId() : -1,
                                                     bestGeom != 0 ? bestDistance : 0.0f, targetGeoms};
            EventDispatcher::Dispatch(EngineProtocolEvent_GunShotResolved, &event);
        }
    }

    float Shots::NearestContact(std::uintptr_t ray, std::uintptr_t geom, const float* start)
    {
        alignas(16) std::uint8_t contacts[MaximumContacts * ContactStride]{};
        const int count = reinterpret_cast<CollideFunction>(Protocol::Get().shots.geomCollide)(
            ray, geom, MaximumContacts, contacts, ContactStride);
        float nearest = -1.0f;
        for (int index = 0; index < count && index < MaximumContacts; ++index)
        {
            float point[3]{};
            std::memcpy(point, contacts + index * ContactStride, sizeof(point));
            const float dx = point[0] - start[0];
            const float dy = point[1] - start[1];
            const float dz = point[2] - start[2];
            const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (nearest < 0.0f || distance < nearest)
            {
                nearest = distance;
            }
        }
        return nearest;
    }

    // The bullet's own SetPosition and SetDirection (as its shot placed it): its ray's geom follows
    // its body at once.
    void Shots::PlaceRay(std::uintptr_t bullet, const float* start, const float* direction)
    {
        hta::Bullet& game = *hta::Bullet::At(bullet);
        game.SetPosition(start);
        game.SetDirection(direction);
    }

    std::uintptr_t Shots::GetRayGeom(std::uintptr_t bullet)
    {
        const hta::PhysicBody* const body = hta::Bullet::At(bullet)->body;
        const hta::Geom* const first = body != nullptr && body->geoms != nullptr ? body->geoms[0] : nullptr;
        const hta::Geom* const ray = first != nullptr ? first->inner : nullptr;
        return ray != nullptr ? reinterpret_cast<std::uintptr_t>(ray->handle) : 0;
    }

    // The objects a vehicle's geoms carry as their data: its parts (each its own) and its wheels with their bodies (a
    // wheel is a SimplePhysicObj: its body's geoms). A geom is the vehicle's when its data is one of them - no
    // PhysicBody's owner (+0x140) is read: the test meets geoms the game's pass does not, and a SphericBody among them
    // held no object there.
    std::set<std::uintptr_t> Shots::CollectGeomObjects(std::uintptr_t vehicle)
    {
        std::set<std::uintptr_t> objects;
        const hta::Vehicle& truck = *hta::Vehicle::At(vehicle);
        hta::ForEachObject(truck.parts, hta::MaximumParts, [&objects](std::uintptr_t part) { objects.insert(part); });
        for (const std::byte* entry = truck.wheelsBegin; entry != nullptr && entry < truck.wheelsEnd;
             entry += hta::Vehicle::WheelEntrySize)
        {
            const auto wheel = EngineMemory::Read<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(entry) +
                                                                  hta::Vehicle::WheelEntryObject);
            if (wheel != 0 && EngineObject::At(wheel)->IsKindOf(EngineClasses::SimplePhysicObj))
            {
                objects.insert(wheel);
                objects.insert(reinterpret_cast<std::uintptr_t>(hta::SimplePhysicObj::At(wheel)->body));
            }
        }
        objects.erase(0);
        return objects;
    }

    // A geom's vehicle for a hit on none of the targets, from its object (its data) up the objects' parent ids, which
    // the object container checks (no PhysicBody's owner read, as CollectGeomObjects says): a vehicle part's lead to
    // its vehicle; a wheel's body may lead nowhere (-1 in GunShotResolved).
    std::uintptr_t Shots::GetGeomVehicle(std::uintptr_t geom)
    {
        const auto object = reinterpret_cast<std::uintptr_t>(hta::dxGeom::At(geom)->data);
        return object != 0 ? VehicleHooks::FindOwnerVehicle(object) : 0;
    }

    std::uintptr_t Shots::FindCompound(std::uintptr_t gun, int& index)
    {
        index = 0;
        const int parentId = EngineObject::At(gun)->GetParentId();
        const std::uintptr_t parent = parentId >= 0 ? ObjContainerHooks::FindObject(parentId) : 0;
        if (parent == 0 || !EngineObject::At(parent)->IsKindOf(EngineClasses::CompoundGun))
        {
            return 0;
        }
        int counted = 0;
        hta::ForEachObject(hta::CompoundGun::At(parent)->guns, hta::MaximumParts, [&](std::uintptr_t member)
                                  {
                                      if (member == gun)
                                      {
                                          index = counted;
                                      }
                                      ++counted;
                                  });
        return parent;
    }

    int Shots::GetMember(int gunObjectId, int index)
    {
        const std::uintptr_t gun = ObjContainerHooks::FindObject(gunObjectId);
        if (gun == 0 || index < 0)
        {
            return -1;
        }
        if (!EngineObject::At(gun)->IsKindOf(EngineClasses::CompoundGun))
        {
            return index == 0 ? gunObjectId : -1;
        }
        int counted = 0;
        int found = -1;
        hta::ForEachObject(hta::CompoundGun::At(gun)->guns, hta::MaximumParts, [&](std::uintptr_t member)
                                  {
                                      if (counted++ == index)
                                      {
                                          found = EngineObject::At(member)->GetId();
                                      }
                                  });
        return found;
    }

    bool Shots::GetMuzzle(int gunObjectId, float* muzzle, float* direction)
    {
        const std::uintptr_t gun = ObjContainerHooks::FindObject(gunObjectId);
        if (gun == 0 || !EngineObject::At(gun)->IsKindOf(EngineClasses::Gun) || muzzle == nullptr ||
            direction == nullptr)
        {
            return false;
        }
        alignas(16) float point[4]{};  // the engine writes 4 floats
        alignas(16) float barrel[4]{};
        hta::Gun::At(gun)->GetMuzzlePoint(point);
        hta::Gun::At(gun)->GetBarrelDirection(barrel);
        std::memcpy(muzzle, point, 3 * sizeof(float));
        std::memcpy(direction, barrel, 3 * sizeof(float));
        return true;
    }

    bool Shots::Fire(int gunObjectId, const float* muzzle, const float* direction,
                     const EngineProtocolShotRewindTarget* targets, int count)
    {
        if (firing)
        {
            // a GunShot listener of this very shot: its own shot would end this one's state (the muzzle, the
            // targets) before this one's bullet takes it
            Log::Write("shots: gun {} cannot fire a given shot inside another given shot", gunObjectId);
            return false;
        }
        const std::uintptr_t gun = ObjContainerHooks::FindObject(gunObjectId);
        std::string errorMessage;
        const bool rays = gun != 0 && EngineObject::At(gun)->IsKindOf(EngineClasses::BulletLauncher);
        if (gun == 0 || muzzle == nullptr || direction == nullptr ||
            !Install(errorMessage) || (!rays && !IsProjectileLauncher(gun)) || (rays && count > 0 && !InstallCollisions(errorMessage)))
        {
            Log::Write("shots: gun {} cannot fire a given shot {}", gunObjectId, errorMessage);
            return false;
        }
        hta::Gun& game = *hta::Gun::At(gun);
        if (!game.CanShoot())
        {
            return false;  // empty or recharging, as the game counts it
        }
        // the rate's wait: the caller's (its shots come as they were fired elsewhere)
        const float rate = game.firingRate;
        if (rate > 0.0f)
        {
            const float interval = 60.0f / rate;
            if (game.timeSinceShot < interval)
            {
                game.timeSinceShot = interval;
            }
        }
        firing = true;
        firingGun = gun;
        std::memcpy(firingMuzzle, muzzle, sizeof(firingMuzzle));
        std::memcpy(firingDirection, direction, sizeof(firingDirection));
        std::memcpy(firingSpread, direction, sizeof(firingSpread));
        firingTargets.clear();
        for (int index = 0; rays && targets != nullptr && index < count; ++index)
        {
            Target target;
            target.vehicleId = targets[index].vehicleObjectId;
            std::memcpy(target.position, targets[index].position, sizeof(target.position));
            std::memcpy(target.rotation, targets[index].rotation, sizeof(target.rotation));
            firingTargets.push_back(target);
        }
        const bool shot = game.TryShoot();  // through the patch: TryShootCall tells of the shot
        firing = false;
        firingGun = 0;
        firingTargets.clear();
        return shot;
    }
}
