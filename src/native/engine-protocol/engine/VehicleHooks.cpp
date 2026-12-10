// VehicleHooks.cpp

#include "engine/VehicleHooks.h"
#include "truxx/Server/Objects/FuelBlock.h"

#include "protocol/Protocol.h"
#include "truxx/engine/script/sArgStack.h"
#include "truxx/Server/Objects/Base/VehiclePrototypeInfo.h"
#include "truxx/Server/Objects/Base/DamageInfo.h"
#include "engine/GameMemory.h"
#include "core/ConsoleVariables.h"
#include "truxx/Server/ResourceManager.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/Server/Objects/PhysicBodies/PhysicBody.h"
#include "truxx/Server/Objects/Town.h"
#include "truxx/Server/Objects/Player.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "engine/InfectionZoneHooks.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PhysicObjHooks.h"
#include "engine/VehiclePartDamage.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Cabin.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/engine/ode/sources/contact.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <limits>
#include <utility>

namespace Engine
{
    bool VehicleHooks::InstallAiFire(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleAiFire, &FireAt, originalFireAt, errorMessage);
    }

    void __fastcall VehicleHooks::FireAt(std::uintptr_t vehicle, std::uintptr_t unused, int fire, std::uintptr_t point,
                                    std::uintptr_t target)
    {
        if ((fire & 0xFF) != 0 && !IsAiTarget(target))
        {
            fire = 0;  // an order to fire at a hidden or ignored vehicle stops the fire, whatever picked the target
        }
        EngineProtocolVehicleAiFireEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                               (fire & 0xFF) != 0 ? 1 : 0};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleAiFire, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        originalFireAt(vehicle, unused, fire, point, target);
    }

    void VehicleHooks::InstallAiTargets()
    {
        if (std::exchange(aiTargetsInstalled, true))
        {
            return;
        }
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (std::string errorMessage;
            !InstallAiFire(errorMessage) || !CodePatcher::Install(hooks.objectIsEnemy, &IsEnemyHook, originalIsEnemy, errorMessage))
        {
            Log::Write("vehicle targets: the AI may still target hidden and ignored vehicles: {}", errorMessage);
        }
        const Protocol::PatchedFunction* const calls[] = {
            &hooks.findEnemiesRepositoryCall, &hooks.reportSeenEnemiesRepositoryCall,
            &hooks.staticAutoGunTargetRepositoryCall, &hooks.fireAtNearestTargetRepositoryCall};
        static_assert(std::size(calls) == std::size(originalCandidateRepository));
        for (std::size_t index = 0; index < std::size(calls); ++index)
        {
            if (std::string errorMessage; !CodePatcher::InstallCall(*calls[index], &CandidateRepositoryHook,
                                                                    originalCandidateRepository[index], errorMessage))
            {
                Log::Write("vehicle targets: an AI pick may still take hidden and ignored vehicles: {}", errorMessage);
            }
        }
    }

    // Not hidden (SetHidden) and not ignored (SetAiIgnored); no object (a fire at a point) is one.
    bool VehicleHooks::IsAiTarget(std::uintptr_t object)
    {
        if (object == 0)
        {
            return true;
        }
        if (IsHidden(object))
        {
            return false;
        }
        // the very vehicle that was ignored, not one that got its id after a level's load
        const int objectId = EngineObject::At(object)->GetId();
        return std::ranges::none_of(aiIgnoredVehicles, [objectId, object](const PhysicsAnchor& entry)
                                    { return entry.objectId == objectId && entry.object == object; });
    }

    bool VehicleHooks::SetAiIgnored(int objectId, bool ignored)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("vehicle targets: object {} is not a vehicle", objectId);
            return false;
        }
        const auto same = [objectId](const PhysicsAnchor& entry) { return entry.objectId == objectId; };
        std::erase_if(aiIgnoredVehicles, same);
        if (!ignored)
        {
            return true;
        }
        // its entry ends with the vehicle (Forget), which the removal patch tells of
        if (std::string errorMessage; !ObjContainerHooks::InstallRemoval(errorMessage))
        {
            Log::Write("vehicle targets: the vehicle's removal would go unseen: {}", errorMessage);
            return false;
        }
        InstallAiTargets();
        aiIgnoredVehicles.push_back({objectId, vehicle});
        return true;
    }

    int __fastcall VehicleHooks::IsEnemyHook(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t other)
    {
        return originalIsEnemy(object, unused, other) != 0 && IsAiTarget(object) && IsAiTarget(other) ? 1 : 0;
    }

    // The callers test the result only for null (in a repository: no candidate), so a hidden or ignored vehicle
    // reads as lying in one, the object itself standing for it.
    std::uintptr_t __fastcall VehicleHooks::CandidateRepositoryHook(std::uintptr_t object, std::uintptr_t unused)
    {
        if (!IsAiTarget(object))
        {
            return object;
        }
        const auto original = std::ranges::find_if(originalCandidateRepository,
                                                   [](GetRepositoryFunction function) { return function != nullptr; });
        return (*original)(object, unused);
    }

    bool VehicleHooks::InstallDestination(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleSetDestination, &SetDestination,
                                    originalSetDestination, errorMessage);
    }

    bool VehicleHooks::InstallHeadlights(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleSetHeadlights, &SetHeadlightsHook,
                                    originalSetHeadlights, errorMessage);
    }

    bool VehicleHooks::InstallGetUnstuckAsked(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleGetUnstuckAsked, &GetUnstuckAskedHook,
                                    originalGetUnstuckAsked, errorMessage);
    }

    void __fastcall VehicleHooks::GetUnstuckAskedHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        EngineProtocolVehicleGetUnstuckAskedEvent event{EngineObject::At(vehicle)->GetId()};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleGetUnstuckAsked, &event) !=
            EngineProtocolEventResult_Block)
        {
            originalGetUnstuckAsked(vehicle, unused);
        }
    }

    bool VehicleHooks::GetUnstuck(int objectId)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("get unstuck: object {} is not a vehicle", objectId);
            return false;
        }
        if (!PhysicObjHooks::HasBody(vehicle))
        {
            return false;
        }
        hta::Vehicle::At(vehicle)->GetOutOfDifficultPlace();
        return true;
    }

    bool VehicleHooks::InstallHorn(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (originalSetHorn != nullptr)
        {
            return true;
        }
        if (!CodePatcher::Install(hooks.vehicleSetHorn, &SetHornHook, originalSetHorn, errorMessage))
        {
            return false;
        }
        // needs the vehicle SetHornHook records, so only together with it
        if (std::string callError;
            !CodePatcher::InstallCall(hooks.hornGameEventCall, &RaiseHornGameEvent, originalRaiseHornGameEvent, callError))
        {
            Log::Write("horn: GE_PLAYER_VEHICLE_HORN stays raised for every vehicle: {}", callError);
        }
        return true;
    }

    bool VehicleHooks::InstallAim(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleUpdateAim, &UpdateAimHook, originalUpdateAim,
                                    errorMessage);
    }

    bool VehicleHooks::InstallDie(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleDie, &DieHook, originalDie, errorMessage);
    }

    bool VehicleHooks::InstallDamage(std::string& errorMessage)
    {
        return originalDamage != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.vehicleDamage, &DamageHook, originalDamage, errorMessage);
    }

    bool VehicleHooks::InstallContacts(std::string& errorMessage)
    {
        return originalContact != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.vehicleCollision, &ContactHook, originalContact, errorMessage);
    }

    int __fastcall VehicleHooks::ContactHook(std::uintptr_t partA, std::uintptr_t partB, std::uintptr_t contacts,
                                             std::int32_t count, std::int32_t order)
    {
        const std::uintptr_t vehicleA = FindOwnerVehicle(partA);
        const std::uintptr_t vehicleB = FindOwnerVehicle(partB);
        if (count <= 0 || contacts == 0 || vehicleA == 0 || vehicleB == 0 || !PhysicObjHooks::HasBody(vehicleA) ||
            !PhysicObjHooks::HasBody(vehicleB) || !EventDispatcher::HasListeners(EngineProtocolEvent_VehicleContact))
        {
            return originalContact(partA, partB, contacts, count, order);
        }
        const hta::dContact& contact = *hta::dContact::At(contacts);  // the handler reads only the first
        EngineProtocolVehicleContactEvent event{};
        event.vehicleObjectId = hta::Obj::At(vehicleA)->id;
        event.vehicle = reinterpret_cast<void*>(vehicleA);
        event.otherVehicleObjectId = hta::Obj::At(vehicleB)->id;
        event.otherVehicle = reinterpret_cast<void*>(vehicleB);
        event.slotName = hta::VehiclePart::At(partA)->slotName;
        event.otherSlotName = hta::VehiclePart::At(partB)->slotName;
        std::copy_n(contact.position, 3, event.point);
        std::copy_n(contact.normal, 3, event.normal);
        alignas(16) float velocity[4]{};
        hta::PhysicObj::At(vehicleA)->GetLinearVelocity(velocity);
        std::copy_n(velocity, 3, event.linearVelocity);
        hta::PhysicObj::At(vehicleB)->GetLinearVelocity(velocity);
        std::copy_n(velocity, 3, event.otherLinearVelocity);
        if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleContact, &event) == EngineProtocolEventResult_Block)
        {
            return 1;  // as the handler's every way out: the physics makes the contact's joints
        }
        return originalContact(partA, partB, contacts, count, order);
    }

    // The handler's damage reads each vehicle's body velocity at the contact's point ([physic-body] get-point-velocity:
    // the linear velocity plus the spin times the point's distance from the body's centre). The contact's point is
    // another game's, away from where this game's body is: each body gets the contact's linear velocity and no spin
    // for the call alone, then its own again, so the physics goes on with its own.
    bool VehicleHooks::RunContact(const EngineProtocolVehicleContact& contact)
    {
        const std::uintptr_t vehicleA = ObjContainerHooks::FindObject(contact.vehicleObjectId);
        const std::uintptr_t vehicleB = ObjContainerHooks::FindObject(contact.otherVehicleObjectId);
        if (vehicleA == 0 || vehicleB == 0 || vehicleA == vehicleB || contact.slotName == nullptr ||
            contact.otherSlotName == nullptr || !EngineObject::At(vehicleA)->IsKindOf(EngineClasses::Vehicle) ||
            !EngineObject::At(vehicleB)->IsKindOf(EngineClasses::Vehicle) || !PhysicObjHooks::HasBody(vehicleA) ||
            !PhysicObjHooks::HasBody(vehicleB))
        {
            return false;
        }
        const char* nameA = contact.slotName;  // FindPart takes a name object, its char* first
        const char* nameB = contact.otherSlotName;
        const auto partA = reinterpret_cast<std::uintptr_t>(hta::ComplexPhysicObj::At(vehicleA)->FindPart(&nameA));
        const auto partB = reinterpret_cast<std::uintptr_t>(hta::ComplexPhysicObj::At(vehicleB)->FindPart(&nameB));
        const ContactFunction function = originalContact != nullptr
                                              ? originalContact
                                              : reinterpret_cast<ContactFunction>(Protocol::Get().hooks.vehicleCollision.address);
        if (partA == 0 || partB == 0 || function == nullptr)
        {
            return false;
        }
        alignas(16) std::byte buffer[hta::dContact::Size]{};
        hta::dContact& touch = *hta::dContact::At(reinterpret_cast<std::uintptr_t>(buffer));
        std::copy_n(contact.point, 3, touch.position);
        std::copy_n(contact.normal, 3, touch.normal);
        alignas(16) float ownA[4]{};
        alignas(16) float ownB[4]{};
        alignas(16) float spinA[4]{};
        alignas(16) float spinB[4]{};
        alignas(16) const float still[4]{};
        alignas(16) float setA[4]{contact.linearVelocity[0], contact.linearVelocity[1], contact.linearVelocity[2], 0.0f};
        alignas(16) float setB[4]{contact.otherLinearVelocity[0], contact.otherLinearVelocity[1],
                                  contact.otherLinearVelocity[2], 0.0f};
        hta::PhysicObj::At(vehicleA)->GetLinearVelocity(ownA);
        hta::PhysicObj::At(vehicleB)->GetLinearVelocity(ownB);
        hta::PhysicObj::At(vehicleA)->GetAngularVelocity(spinA);
        hta::PhysicObj::At(vehicleB)->GetAngularVelocity(spinB);
        hta::PhysicObj::At(vehicleA)->SetLinearVelocityBase(setA);
        hta::PhysicObj::At(vehicleB)->SetLinearVelocityBase(setB);
        hta::PhysicObj::At(vehicleA)->SetAngularVelocity(still);
        hta::PhysicObj::At(vehicleB)->SetAngularVelocity(still);
        function(partA, partB, reinterpret_cast<std::uintptr_t>(buffer), 1, 0);
        // the damage may have killed one: its body stays until the object goes, so it is still there to restore
        if (PhysicObjHooks::HasBody(vehicleA))
        {
            hta::PhysicObj::At(vehicleA)->SetLinearVelocityBase(ownA);
            hta::PhysicObj::At(vehicleA)->SetAngularVelocity(spinA);
        }
        if (PhysicObjHooks::HasBody(vehicleB))
        {
            hta::PhysicObj::At(vehicleB)->SetLinearVelocityBase(ownB);
            hta::PhysicObj::At(vehicleB)->SetAngularVelocity(spinB);
        }
        return true;
    }

    bool VehicleHooks::SetRamsAsPlayer(std::int32_t objectId, bool rams)
    {
        std::erase_if(rammingVehicles, [objectId](const PhysicsAnchor& entry) { return entry.objectId == objectId; });
        if (!rams)
        {
            return true;
        }
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("vehicle rams: object {} is not a vehicle", objectId);
            return false;
        }
        if (std::string errorMessage; !InstallDamage(errorMessage))
        {
            Log::Write("vehicle rams: only the player's rams are multiplied: {}", errorMessage);
            return false;
        }
        rammingVehicles.push_back({objectId, object});
        return true;
    }

    // The engine's own rule (Vehicle::Damage 0x005E6DB3 .. 0x005E6DEC), for the vehicles given to
    // SetRamsAsPlayer: a hit whose damaging object is a player-controlled Vehicle - a ram - on a
    // vehicle that is not player-controlled is multiplied by the console variable
    // ai_enemies_ramming_damage_coeff. The rule sits inside Damage, with no function of its own to
    // call, and the vehicle's player-controlled flag stays (the engine reads it elsewhere too).
    float VehicleHooks::GetRamCoefficient(std::uintptr_t vehicle, std::uintptr_t damageInfo)
    {
        if (rammingVehicles.empty())
        {
            return 1.0f;
        }
        // gone, or its id names another object: a level's load gives the ids out again
        std::erase_if(rammingVehicles, [](const PhysicsAnchor& entry)
                      { return ObjContainerHooks::FindObject(entry.objectId) != entry.object; });
        if (hta::Vehicle::At(vehicle)->playerControlled != 0)
        {
            return 1.0f;
        }
        const std::int32_t damagerId = hta::DamageInfo::At(damageInfo)->damagerId;
        const auto rammer = std::ranges::find_if(rammingVehicles, [damagerId](const PhysicsAnchor& entry)
                                                 { return entry.objectId == damagerId; });
        if (rammer == rammingVehicles.end() ||
            hta::Vehicle::At(rammer->object)->playerControlled != 0)
        {
            return 1.0f;  // no ram of such a vehicle, or a player-controlled one (the engine scales it)
        }
        return GameMemory::ReadConsoleVariable(hta::ConsoleVariables::AiEnemiesRammingDamageCoeff).value_or(1.0f);
    }

    float VehicleHooks::GetTopSpeed(std::uintptr_t vehicle)
    {
        return vehicle != 0 ? hta::Vehicle::At(vehicle)->GetTopSpeed() : -1.0f;
    }

    // Vehicle::Update's own step (0x005EC6B1 .. 0x005EC6FF): mass * |drive-direction| * the cabin's
    // fuel consumption * seconds * the scale, added (subtracted: the block's own factor) to the
    // chassis' fuel through its property
    bool VehicleHooks::BurnFuel(std::uintptr_t vehicle, float seconds)
    {
        const Protocol::VehiclePhysics& data = Protocol::Get().vehiclePhysics;
        if (vehicle == 0 || data.fuelBurnScale.address == 0)
        {
            return false;
        }
        hta::Vehicle& game = *hta::Vehicle::At(vehicle);
        const hta::Cabin* const cabin = game.GetCabin();
        hta::FuelBlock* const fuel = game.GetChassisFuel();
        if (cabin == nullptr || fuel == nullptr)
        {
            return false;
        }
        const float amount = game.GetMass() * std::fabs(game.driveDirection) *
                             cabin->fuelConsumption * seconds *
                             EngineMemory::Read<float>(data.fuelBurnScale.address);
        fuel->AddToProperty(amount);
        return true;
    }

    bool VehicleHooks::SetPlayerFuelBurn(bool burns, std::string& errorMessage)
    {
        const Protocol::PatchedFunction& scale = Protocol::Get().vehiclePhysics.fuelBurnScale;
        if (burns)
        {
            return CodePatcher::Restore(scale, errorMessage);
        }
        const std::byte zero[sizeof(float)]{};
        return CodePatcher::Replace(scale, zero, errorMessage);
    }

    bool VehicleHooks::SetGhost(std::int32_t objectId, bool ghost)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        if (ghost && (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle)))
        {
            Log::Write("vehicle {}: no vehicle to make a ghost", objectId);
            return false;
        }
        if (ghost)
        {
            // its entry ends with the vehicle (Forget), which the removal patch tells of
            const Protocol::Hooks& hooks = Protocol::Get().hooks;
            if (std::string errorMessage;
                !ObjContainerHooks::InstallRemoval(errorMessage) ||
                !CodePatcher::Install(hooks.collisionDispatch, &CollideHook, originalCollide, errorMessage) ||
                !CodePatcher::Install(hooks.collisionPass, &CollisionPassHook, originalCollisionPass, errorMessage))
            {
                Log::Write("vehicle {}: cannot be a ghost: {}", objectId, errorMessage);
                return false;
            }
        }
        if (ghost)
        {
            ghosts.insert(objectId);
        }
        else
        {
            ghosts.erase(objectId);
        }
        releasing.erase(objectId);
        return true;
    }

    bool VehicleHooks::SetSolid(std::int32_t objectId, bool solid)
    {
        if (!solid)
        {
            const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
            if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj))
            {
                Log::Write("physics object {}: no physics object to make not solid", objectId);
                return false;
            }
            // its entry ends with the object (Forget), which the removal patch tells of
            if (std::string errorMessage;
                !ObjContainerHooks::InstallRemoval(errorMessage) ||
                !CodePatcher::Install(Protocol::Get().hooks.collisionDispatch, &CollideHook, originalCollide, errorMessage))
            {
                Log::Write("physics object {}: stays solid: {}", objectId, errorMessage);
                return false;
            }
        }
        if (solid)
        {
            notSolid.erase(objectId);
        }
        else
        {
            notSolid.insert(objectId);
        }
        return true;
    }

    // Inside another vehicle the physics would throw the two apart: the collision pass makes the
    // ghost solid once it touches none.
    bool VehicleHooks::RemoveGhostWhenPossible(std::int32_t objectId)
    {
        if (!ghosts.contains(objectId))
        {
            return false;
        }
        if (!touched.contains(objectId))
        {
            ghosts.erase(objectId);
            releasing.erase(objectId);
            return false;  // apart from the other vehicles already
        }
        releasing.insert(objectId);
        return true;
    }

    // The collision pass: a ghost to be removed (RemoveGhostWhenPossible) that touched no other vehicle in it is solid again. A
    // pass that did not run (a paused game's step) dispatches no pair and leaves them as they are.
    void __fastcall VehicleHooks::CollisionPassHook(std::uintptr_t scene, std::uintptr_t unused, float step)
    {
        touching.clear();
        collided = false;
        originalCollisionPass(scene, unused, step);
        if (!collided)
        {
            return;
        }
        touched = touching;
        std::vector<std::int32_t> released;
        for (auto vehicle = releasing.begin(); vehicle != releasing.end();)
        {
            if (touching.contains(*vehicle))
            {
                ++vehicle;
                continue;
            }
            ghosts.erase(*vehicle);
            released.push_back(*vehicle);
            vehicle = releasing.erase(vehicle);
        }
        for (const std::int32_t vehicle : released)
        {
            Log::Write("vehicle {}: no longer a ghost (it touches no other vehicle)", vehicle);
            EngineProtocolVehicleGhostRemovedEvent event{vehicle};
            EventDispatcher::Dispatch(EngineProtocolEvent_VehicleGhostRemoved, &event);
        }
    }

    std::uintptr_t VehicleHooks::FindOwnerVehicle(std::uintptr_t object)
    {
        // a vehicle's parts and wheels hang on it a few levels deep at most
        constexpr int MaximumDepth = 6;
        for (int depth = 0; object != 0 && depth < MaximumDepth; ++depth)
        {
            if (EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle))
            {
                return object;
            }
            const int parentId = EngineObject::At(object)->GetParentId();
            object = parentId >= 0 ? ObjContainerHooks::FindObject(parentId) : 0;
        }
        return 0;
    }

    // A ghost and another vehicle: no handler, no contacts (the near callback makes none for 0). The physics' collision
    // pass runs on the game thread, as do the API calls that change the sets.
    int __fastcall VehicleHooks::CollideHook(std::uintptr_t objectA, std::uintptr_t objectB, std::uintptr_t contacts,
                                        std::int32_t count)
    {
        collided = true;
        if (!notSolid.empty())
        {
            // the pair's objects as the collision near callback takes them: a PhysicBody's owner when it has one, but a
            // vehicle part itself - which counts as its vehicle (by its parent ids: SetSolid takes PhysicObjs)
            const auto idOf = [](std::uintptr_t object) -> std::int32_t
            {
                if (object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::VehiclePart))
                {
                    object = FindOwnerVehicle(object);
                }
                else if (object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::PhysicBody))
                {
                    if (const auto owner = reinterpret_cast<std::uintptr_t>(hta::PhysicBody::At(object)->GetOwner()); owner != 0)
                    {
                        object = owner;
                    }
                }
                return object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj)
                           ? EngineObject::At(object)->GetId()
                           : -1;
            };
            if (notSolid.contains(idOf(objectA)) || notSolid.contains(idOf(objectB)))
            {
                return 0;
            }
        }
        if (!ghosts.empty())
        {
            const std::uintptr_t vehicleA = FindOwnerVehicle(objectA);
            const std::uintptr_t vehicleB = vehicleA != 0 ? FindOwnerVehicle(objectB) : 0;
            if (vehicleB != 0 && vehicleA != vehicleB)
            {
                const std::int32_t idA = EngineObject::At(vehicleA)->GetId();
                const std::int32_t idB = EngineObject::At(vehicleB)->GetId();
                if (ghosts.contains(idA) || ghosts.contains(idB))
                {
                    touching.insert(idA);
                    touching.insert(idB);
                    return 0;
                }
            }
        }
        return originalCollide(objectA, objectB, contacts, count);
    }

    bool VehicleHooks::InstallDropChest(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleDropChest, &DropChestHook, originalDropChest,
                                    errorMessage);
    }

    bool VehicleHooks::InstallCustomControl(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleLuaSetCustomControl, &LuaSetCustomControlHook,
                                    originalLuaSetCustomControl, errorMessage);
    }

    bool VehicleHooks::InstallAppearance(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.vehicleSetPart, &SetPartHook, originalSetPart,
                                    errorMessage) &&
               CodePatcher::Install(Protocol::Get().hooks.vehicleSetSkin, &SetSkinHook, originalSetSkin,
                                    errorMessage);
    }

    void __fastcall VehicleHooks::SetDestination(std::uintptr_t vehicle, std::uintptr_t unused, const float* destination)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_VehicleDestination))
        {
            EngineProtocolVehicleDestinationEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                        destination};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleDestination, &event) ==
                EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalSetDestination(vehicle, unused, destination);
    }

    void VehicleHooks::SetHeadlights(std::uintptr_t vehicle, bool on)
    {
        if (vehicle == 0)
        {
            return;
        }
        // not patched (nobody listens): the engine's own function
        const SetSwitchFunction setHeadlights =
            originalSetHeadlights != nullptr
                ? originalSetHeadlights
                : reinterpret_cast<SetSwitchFunction>(Protocol::Get().hooks.vehicleSetHeadlights.address);
        setHeadlights(vehicle, 0, on ? 1 : 0);
    }

    // The engine calls it every frame for most vehicles; the event is raised only for a change.
    void __fastcall VehicleHooks::SetHeadlightsHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t on)
    {
        const bool turnOn = (on & 0xFF) != 0;  // a bool argument: only its low byte counts
        if (turnOn != AreHeadlightsOn(vehicle) && EventDispatcher::HasListeners(EngineProtocolEvent_VehicleHeadlights))
        {
            EngineProtocolVehicleHeadlightsEvent event{EngineObject::At(vehicle)->GetId(),
                                                       reinterpret_cast<void*>(vehicle), turnOn ? 1 : 0};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleHeadlights, &event) ==
                EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalSetHeadlights(vehicle, unused, on);
    }

    void VehicleHooks::SetHorn(std::uintptr_t vehicle, bool on)
    {
        if (vehicle == 0)
        {
            return;
        }
        // patched now if nobody listened yet: a horn set here must not reach the player's towns
        if (std::string errorMessage; originalSetHorn == nullptr && !InstallHorn(errorMessage))
        {
            reinterpret_cast<SetSwitchFunction>(Protocol::Get().hooks.vehicleSetHorn.address)(vehicle, 0, on ? 1 : 0);
            return;
        }
        CallSetHorn(vehicle, on ? 1 : 0);
    }

    void VehicleHooks::CallSetHorn(std::uintptr_t vehicle, std::uintptr_t on)
    {
        const std::uintptr_t outerVehicle = hornVehicle;
        hornVehicle = vehicle;
        originalSetHorn(vehicle, 0, on);
        hornVehicle = outerVehicle;
    }

    // SetHorn raises GE_PLAYER_VEHICLE_HORN when any vehicle's horn stops, and a town near the
    // player then lets the player in: only the player's own horn may do that.
    void __fastcall VehicleHooks::RaiseHornGameEvent(std::uintptr_t player, std::uintptr_t unused, std::int32_t gameEvent,
                                                float value, GameEventObjects first, GameEventObjects second)
    {
        if (hornVehicle != 0 && hta::Vehicle::At(hornVehicle)->playerControlled == 0)
        {
            return;
        }
        originalRaiseHornGameEvent(player, unused, gameEvent, value, first, second);
    }

    // The player's controls call it every frame; the event is raised only for a change.
    void __fastcall VehicleHooks::SetHornHook(std::uintptr_t vehicle, [[maybe_unused]] std::uintptr_t unused, std::uintptr_t on)
    {
        const bool turnOn = (on & 0xFF) != 0;  // a bool argument: only its low byte counts
        if (turnOn != IsHornSounding(vehicle) && EventDispatcher::HasListeners(EngineProtocolEvent_VehicleHorn))
        {
            EngineProtocolVehicleHornEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                 turnOn ? 1 : 0};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleHorn, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        CallSetHorn(vehicle, on);
    }

    // The engine's aiming writes the vehicle under the cursor; the events follow its changes.
    void __fastcall VehicleHooks::UpdateAimHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t argument)
    {
        const std::int32_t previousTarget = hta::Vehicle::At(vehicle)->cursorTarget;
        originalUpdateAim(vehicle, unused, argument);
        const std::int32_t target = hta::Vehicle::At(vehicle)->cursorTarget;
        if (target == previousTarget)
        {
            return;
        }
        if (previousTarget >= 0)
        {
            RaiseAimEvent(EngineProtocolEvent_VehicleAimStopped, vehicle, previousTarget);
        }
        if (target >= 0)
        {
            RaiseAimEvent(EngineProtocolEvent_VehicleAimStarted, vehicle, target);
        }
    }

    // Only the player's vehicle raises the event; the death of every other one is the engine's.
    void __fastcall VehicleHooks::DieHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        if (hta::Vehicle::At(vehicle)->playerControlled == 0 ||
            !EventDispatcher::HasListeners(EngineProtocolEvent_PlayerVehicleDestroyed))
        {
            originalDie(vehicle, unused);
            return;
        }
        const EngineObject* const object = EngineObject::At(vehicle);
        EngineProtocolPlayerVehicleDestroyedEvent event{object->GetId(), reinterpret_cast<void*>(vehicle),
                                                        object->GetLastDamageSource()};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_PlayerVehicleDestroyed, &event) !=
            EngineProtocolEventResult_Block)
        {
            originalDie(vehicle, unused);
            return;
        }
        // Die reads the flag only for the player's death (statistics, PlayerDead, the menu). It
        // stays off: the wreck is not the player's vehicle, and the engine reads a
        // player-controlled vehicle's CHASSIS part without checking it is there ([vehicle]
        // get-top-speed), which the death may have broken off (an access violation then)
        hta::Vehicle::At(vehicle)->playerControlled = 0;
        originalDie(vehicle, unused);
    }

    // God mode (Lua setGodMode) makes Damage do nothing: no event then. The hit on the part
    // (VehiclePartDamage's event) tells the damage source it has from here.
    void __fastcall VehicleHooks::DamageHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t damageInfo)
    {
        hta::DamageInfo* const info = hta::DamageInfo::At(damageInfo);
        const std::int32_t source = info != nullptr ? info->sourceId : -1;
        const std::int32_t outerSource = VehiclePartDamage::SetDamageSource(source);
        if (damageInfo != 0 && hta::Vehicle::At(vehicle)->godMode == 0 &&
            EventDispatcher::HasListeners(EngineProtocolEvent_VehicleDamage))
        {
            EngineProtocolVehicleDamageEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                   source, info->amount, info->type, 0};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleDamage, &event) == EngineProtocolEventResult_Block)
            {
                if (event.hitMarksOnly != 0)
                {
                    AddHitMarks(vehicle, damageInfo);
                }
                VehiclePartDamage::SetDamageSource(outerSource);
                return;
            }
        }
        // a ram as the player's: its amount multiplied while the engine takes it, then as it was (the
        // caller's info may serve more hits)
        const float ramCoefficient = damageInfo != 0 ? GetRamCoefficient(vehicle, damageInfo) : 1.0f;
        const float amount = ramCoefficient != 1.0f ? info->amount : 0.0f;
        if (ramCoefficient != 1.0f)
        {
            info->amount = amount * ramCoefficient;
        }
        originalDamage(vehicle, unused, damageInfo);
        if (ramCoefficient != 1.0f)
        {
            info->amount = amount;
        }
        if (EventDispatcher::HasListeners(EngineProtocolEvent_VehicleDamaged))
        {
            EngineProtocolVehicleDamagedEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle), source,
                                                    info != nullptr ? info->type : -1};
            EventDispatcher::Dispatch(EngineProtocolEvent_VehicleDamaged, &event);
        }
        VehiclePartDamage::SetDamageSource(outerSource);
    }

    // The bullet hole of a hit without its damage. Damage itself cannot do it: it returns for an
    // amount below 0.01, and every loss is the amount scaled. So the part of Damage that marks the
    // hit part (0x005E706B..0x005E70EC) is done here with the group damage 0: VehiclePart::DamageGroup
    // adds the decal to the hit group and lowers its health by nothing (its visual state stays).
    // Like Damage: only for a vehicle with its physics body, not for the damage type Damage skips.
    void VehicleHooks::AddHitMarks(std::uintptr_t vehicle, std::uintptr_t damageInfo)
    {
        const hta::DamageInfo& info = *hta::DamageInfo::At(damageInfo);
        if (hta::Vehicle::At(vehicle)->physicsBody == nullptr || info.type == hta::DamageInfo::TypeWithoutHitMarks)
        {
            return;
        }
        const auto part = reinterpret_cast<std::uintptr_t>(
            hta::Vehicle::At(vehicle)->FindPart(&info.partName));
        if (part == 0)
        {
            return;
        }
        GroupDamage groupDamage{};
        static_assert(sizeof(groupDamage.hit) == sizeof(info.hit));
        std::memcpy(groupDamage.hit, info.hit, sizeof(groupDamage.hit));
        groupDamage.amount = 0.0f;
        groupDamage.decal = info.decal;
        VehiclePartDamage::DamageGroup(part, &groupDamage);
    }

    // Reads the arguments with the binding's own calls (0x005D028D: the vehicle, argument 0;
    // 0x005D0298: the switch, argument 1) before the binding runs: the change is raised first.
    int __fastcall VehicleHooks::LuaSetCustomControlHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_VehicleCustomControl))
        {
            hta::sArgStack& stack = *hta::sArgStack::At(arguments);
            const auto vehicle = reinterpret_cast<std::uintptr_t>(
                stack.GetObj(0, reinterpret_cast<const char*>(Protocol::Get().luaArguments.vehicleClassName)));
            const bool enabled = stack.GetBool(1);
            if (vehicle != 0 && enabled != IsCustomControlEnabled(vehicle))
            {
                EngineProtocolVehicleCustomControlEvent event{EngineObject::At(vehicle)->GetId(),
                                                              reinterpret_cast<void*>(vehicle), enabled ? 1 : 0};
                if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleCustomControl, &event) ==
                    EngineProtocolEventResult_Block)
                {
                    return 1;  // what the binding returns
                }
            }
        }
        return originalLuaSetCustomControl(arguments, unused);
    }

    // The slot's name is read before the call (the name object may be the part's own, gone with it).
    std::uintptr_t __fastcall VehicleHooks::SetPartHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t slotName,
                                                   std::uintptr_t part, std::int32_t flag)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_VehicleAppearance))
        {
            return originalSetPart(vehicle, unused, slotName, part, flag);
        }
        const auto name = slotName != 0 ? EngineMemory::Read<const char*>(slotName) : nullptr;
        const std::string slot = name != nullptr ? name : "";
        const std::uintptr_t result = originalSetPart(vehicle, unused, slotName, part, flag);
        EngineProtocolVehicleAppearanceEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                   slot.c_str(), -1};
        EventDispatcher::Dispatch(EngineProtocolEvent_VehicleAppearance, &event);
        return result;
    }

    void __fastcall VehicleHooks::SetSkinHook(std::uintptr_t vehicle, std::uintptr_t unused, std::int32_t skin)
    {
        originalSetSkin(vehicle, unused, skin);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_VehicleAppearance))
        {
            EngineProtocolVehicleAppearanceEvent event{EngineObject::At(vehicle)->GetId(),
                                                       reinterpret_cast<void*>(vehicle), nullptr, skin};
            EventDispatcher::Dispatch(EngineProtocolEvent_VehicleAppearance, &event);
        }
    }

    // Raised whether or not the game's VehiclesDropChests setting lets DropChest drop anything.
    void __fastcall VehicleHooks::DropChestHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_VehicleDropChest))
        {
            EngineProtocolVehicleDropChestEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle), 0};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_VehicleDropChest, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
            // the game's own drop with its gun chance 0 for this call: the cargo goes by its chance, no gun
            if (const std::uintptr_t gunChance = Protocol::Get().inventory.dropGunChance; event.keepGuns != 0 && gunChance != 0)
            {
                const auto chance = EngineMemory::Read<float>(gunChance);
                EngineMemory::Write<float>(gunChance, 0.0f);
                originalDropChest(vehicle, unused);
                EngineMemory::Write<float>(gunChance, chance);
                return;
            }
        }
        originalDropChest(vehicle, unused);
    }

    bool VehicleHooks::SetPhysicsAnchor(int objectId, bool anchor)
    {
        if (!anchor)
        {
            std::erase_if(physicsAnchors, [objectId](const PhysicsAnchor& entry) { return entry.objectId == objectId; });
            return true;
        }
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("vehicle physics: object {} is not a vehicle", objectId);
            return false;
        }
        if (std::string errorMessage; !CodePatcher::Install(Protocol::Get().hooks.vehicleUpdatePhysics,
                                                             &UpdatePhysicsHook, originalUpdatePhysics, errorMessage))
        {
            Log::Write("vehicle physics: the game's distance to the player stays: {}", errorMessage);
            return false;
        }
        if (std::string errorMessage; !InfectionZoneHooks::Install(errorMessage))
        {
            Log::Write("vehicle physics: the infection zones follow the player's vehicle alone: {}", errorMessage);
        }
        std::erase_if(physicsAnchors, [objectId](const PhysicsAnchor& entry) { return entry.objectId == objectId; });
        physicsAnchors.push_back({objectId, object});
        return true;
    }

    bool VehicleHooks::SetGodMode(int objectId, bool on)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("vehicle god mode: object {} is not a vehicle", objectId);
            return false;
        }
        // hidden: god mode on until it is shown, then the one it had
        const auto hidden = std::ranges::find_if(hiddenVehicles, [objectId, vehicle](const HiddenVehicle& entry)
                                                 { return entry.objectId == objectId && entry.object == vehicle; });
        if (hidden != hiddenVehicles.end())
        {
            hidden->godMode = on ? 1 : 0;
            return true;
        }
        hta::Vehicle::At(vehicle)->SetTownPathFlag(on);
        return true;
    }

    bool VehicleHooks::Show(int objectId)
    {
        if (std::ranges::any_of(hiddenVehicles, [objectId](const HiddenVehicle& entry) { return entry.objectId == objectId; }))
        {
            return SetHidden(objectId, false);
        }
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("vehicle showing: object {} is not a vehicle", objectId);
            return false;
        }
        hta::Vehicle::At(vehicle)->Show();
        return true;
    }

    bool VehicleHooks::SetHidden(int objectId, bool hidden)
    {
        // gone, or its id names another object: a level's load gives the ids out again
        std::erase_if(hiddenVehicles, [](const HiddenVehicle& entry)
                      { return ObjContainerHooks::FindObject(entry.objectId) != entry.object; });
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("vehicle hiding: object {} is not a vehicle", objectId);
            return false;
        }
        const auto found = std::ranges::find_if(hiddenVehicles,
                                                [objectId](const HiddenVehicle& entry) { return entry.objectId == objectId; });
        if (hidden == (found != hiddenVehicles.end()))
        {
            return true;
        }
        hta::Vehicle& game = *hta::Vehicle::At(vehicle);
        if (hidden)
        {
            // its entry ends with the vehicle (Forget), which the removal patch tells of
            if (std::string errorMessage; !ObjContainerHooks::InstallRemoval(errorMessage))
            {
                Log::Write("vehicle hiding: the vehicle's removal would go unseen: {}", errorMessage);
                return false;
            }
            if (std::string errorMessage; !CodePatcher::Install(Protocol::Get().hooks.vehicleUpdatePhysics, &UpdatePhysicsHook,
                                                                 originalUpdatePhysics, errorMessage))
            {
                Log::Write("vehicle hiding: its physics would turn on again: {}", errorMessage);
                return false;
            }
            InstallAiTargets();
            HiddenVehicle entry{objectId, vehicle, game.godMode};
            // its place now, while it has its body: with its physics off it has none to read from
            if (PhysicObjHooks::HasBody(vehicle))
            {
                alignas(16) float position[4] = {};
                alignas(16) float rotation[4] = {};
                game.GetPosition(position);
                game.GetRotation(rotation);
                std::copy(std::begin(position), std::end(position), entry.position);
                std::copy(std::begin(rotation), std::end(rotation), entry.rotation);
                entry.placeKnown = true;
            }
            hiddenVehicles.push_back(entry);
            game.godMode = 1;
            game.Hide();
            SetPhysicsEnabled(vehicle, false);
        }
        else
        {
            // where it stands now: its physics turned on again would put it back where its body was
            // left (a truck in a town: where its entry drive ended, by the gate), so it is put there
            // again as the truck deal places a truck (the function table's SetPosition / SetRotation);
            // without a body (its physics off took it), the place it had when hidden
            alignas(16) float position[4] = {};
            alignas(16) float rotation[4] = {};
            bool placeKnown = found->placeKnown;
            std::copy(std::begin(found->position), std::end(found->position), position);
            std::copy(std::begin(found->rotation), std::end(found->rotation), rotation);
            if (PhysicObjHooks::HasBody(vehicle))
            {
                game.GetPosition(position);
                game.GetRotation(rotation);
                placeKnown = true;
            }
            game.godMode = found->godMode;
            hiddenVehicles.erase(found);
            game.Show();
            SetPhysicsEnabled(vehicle, true);  // the distance turns it off again when far
            if (placeKnown)
            {
                game.SetPosition(position);
                game.SetRotation(rotation);
            }
        }
        return true;
    }

    void VehicleHooks::Forget(std::uintptr_t object)
    {
        std::erase_if(hiddenVehicles, [object](const HiddenVehicle& entry) { return entry.object == object; });
        std::erase_if(physicsAnchors, [object](const PhysicsAnchor& entry) { return entry.object == object; });
        std::erase_if(rammingVehicles, [object](const PhysicsAnchor& entry) { return entry.object == object; });
        std::erase_if(aiIgnoredVehicles, [object](const PhysicsAnchor& entry) { return entry.object == object; });
        if (object != 0)
        {
            // its id goes to the next object made
            const std::int32_t objectId = EngineObject::At(object)->GetId();
            for (std::set<std::int32_t>* const ids : {&ghosts, &notSolid, &releasing, &touching, &touched})
            {
                ids->erase(objectId);
            }
        }
    }

    void VehicleHooks::ForgetAll()
    {
        hiddenVehicles.clear();
        physicsAnchors.clear();
        rammingVehicles.clear();
        aiIgnoredVehicles.clear();
        for (std::set<std::int32_t>* const ids : {&ghosts, &notSolid, &releasing, &touching, &touched})
        {
            ids->clear();
        }
    }

    bool VehicleHooks::IsHidden(std::uintptr_t vehicle)
    {
        if (hiddenVehicles.empty())
        {
            return false;
        }
        // the very vehicle that was hidden, not one that got its id after a level's load
        const int objectId = EngineObject::At(vehicle)->GetId();
        return std::ranges::any_of(hiddenVehicles, [objectId, vehicle](const HiddenVehicle& entry)
                                   { return entry.objectId == objectId && entry.object == vehicle; });
    }

    bool VehicleHooks::GetHiddenPosition(std::uintptr_t vehicle, float* position)
    {
        const int objectId = vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1;
        const auto found = std::ranges::find_if(hiddenVehicles, [objectId, vehicle](const HiddenVehicle& entry)
                                                { return entry.objectId == objectId && entry.object == vehicle; });
        if (found == hiddenVehicles.end() || !found->placeKnown)
        {
            return false;
        }
        std::copy(found->position, found->position + 3, position);
        return true;
    }

    // The game's rule with the anchors added: the distance is to the nearest of the player's
    // vehicle and the anchors. The player's vehicle and the one it tows are left alone, as the
    // game does; a hidden vehicle's physics stays off.
    void __fastcall VehicleHooks::UpdatePhysicsHook(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        if (IsHidden(vehicle))
        {
            return;
        }
        const Vector3 position = PhysicObjHooks::GetBodyPosition(vehicle);
        float distance = 0.0f;
        if (!GetPhysicsAnchorDistance(vehicle, position, distance))
        {
            originalUpdatePhysics(vehicle, unused);
            return;
        }
        if (hta::Player* const player = hta::Player::Instance())
        {
            if (const hta::Vehicle* const playerVehicle = player->GetVehicle())
            {
                if (playerVehicle->Address() == vehicle ||
                    ObjContainerHooks::FindObject(playerVehicle->towedVehicleId) == vehicle)
                {
                    return;
                }
                distance = std::min(distance, (PhysicObjHooks::GetBodyPosition(playerVehicle->Address()) - position).Length());
            }
        }
        if (distance < hta::Vehicle::PhysicsTurnOnDistance())
        {
            SetPhysicsEnabled(vehicle, true);
        }
        else if (distance > hta::Vehicle::PhysicsTurnOffDistance())
        {
            SetPhysicsEnabled(vehicle, false);
        }
    }

    bool VehicleHooks::GetPhysicsAnchorDistance(std::uintptr_t vehicle, const Vector3& position, float& distance)
    {
        distance = std::numeric_limits<float>::max();
        bool found = false;
        std::erase_if(physicsAnchors,
                      [&](const PhysicsAnchor& entry)
                      {
                          // gone, or its id names another object: a level's load gives the ids out again
                          const std::uintptr_t anchor = ObjContainerHooks::FindObject(entry.objectId);
                          if (anchor == 0 || anchor != entry.object)
                          {
                              return true;
                          }
                          // an object being made or removed has no physics bodies, and its position
                          // reads them
                          if (EngineMemory::Read<std::uintptr_t>(anchor + Protocol::Get().physicObject.bodies) == 0)
                          {
                              return false;
                          }
                          found = true;
                          distance = std::min(distance, anchor == vehicle ? 0.0f : (PhysicObjHooks::GetBodyPosition(anchor) - position).Length());
                          return false;
                      });
        return found;
    }

    std::vector<std::uintptr_t> VehicleHooks::GetPhysicsAnchorVehicles()
    {
        std::vector<std::uintptr_t> vehicles;
        for (const PhysicsAnchor& entry : physicsAnchors)
        {
            // still the object it was (a level's load gives the ids out again)
            const std::uintptr_t anchor = ObjContainerHooks::FindObject(entry.objectId);
            if (anchor != 0 && anchor == entry.object && IsPlaced(anchor))
            {
                vehicles.push_back(anchor);
            }
        }
        return vehicles;
    }

    bool VehicleHooks::IsPlaced(std::uintptr_t vehicle)
    {
        return EngineMemory::Read<std::uintptr_t>(vehicle + Protocol::Get().physicObject.bodies) != 0 && !IsHidden(vehicle);
    }

    void VehicleHooks::SetPhysicsEnabled(std::uintptr_t vehicle, bool enabled)
    {
        hta::Vehicle::At(vehicle)->SetPhysicsEnabled(enabled);
    }

    void VehicleHooks::RaiseAimEvent(EngineProtocolEventType eventType, std::uintptr_t vehicle, std::int32_t targetObjectId)
    {
        if (EventDispatcher::HasListeners(eventType))
        {
            EngineProtocolVehicleAimEvent event{EngineObject::At(vehicle)->GetId(), reinterpret_cast<void*>(vehicle),
                                                targetObjectId};
            EventDispatcher::Dispatch(eventType, &event);
        }
    }

    bool VehicleHooks::AreHeadlightsOn(std::uintptr_t vehicle)
    {
        const std::int32_t* const lightsState = hta::Vehicle::At(vehicle)->lightsState;
        return lightsState != nullptr &&
               lightsState[hta::Vehicle::LightsStateHeadlights / sizeof(std::int32_t)] == hta::Vehicle::HeadlightsOn;
    }

    bool VehicleHooks::IsHornSounding(std::uintptr_t vehicle)
    {
        return hta::Vehicle::At(vehicle)->horn != 0;
    }

    bool VehicleHooks::IsCustomControlEnabled(std::uintptr_t vehicle)
    {
        return hta::Vehicle::At(vehicle)->customControl != 0;
    }

    bool VehicleHooks::IsLockableTarget(std::int32_t objectId)
    {
        const std::uintptr_t object = objectId >= 0 ? ObjContainerHooks::FindObject(objectId) : 0;
        if (object == 0)
        {
            return false;
        }
        const EngineObject* const engineObject = EngineObject::At(object);
        return (engineObject->IsKindOf(EngineClasses::Vehicle) || engineObject->IsKindOf(EngineClasses::StaticAutoGun)) &&
               engineObject->IsKindOf(EngineClasses::PhysicObj) &&
               // as a town's horn check: [town] object-horn-blocker is the parent repository's getter
               (hta::Obj::At(object)->flags & hta::Town::HornBlockingObjectFlags) == 0 &&
               hta::Obj::At(object)->parentRepository == nullptr;
    }

    // part-fits-vehicle's check of each slot, for the slot of that name: one of the vehicle prototype's
    // slot names, the vehicle has it now, and the part prototype's resource type is of the one the
    // slot's description takes.
    bool VehicleHooks::PartFitsSlot(std::int32_t objectId, const char* slotName, std::int32_t partPrototypeId)
    {
        const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
        const std::uintptr_t part = ObjContainerHooks::GetPrototype(partPrototypeId);
        if (vehicle == 0 || part == 0 || slotName == nullptr || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ||
            ObjContainerHooks::IsPrototypeAbstract(partPrototypeId) ||
            !EngineClass(ObjContainerHooks::GetPrototypeClass(partPrototypeId)).IsKindOf(EngineClasses::VehiclePart))
        {
            return false;
        }
        // part-fits-vehicle asks the vehicle for its prototype: the one of its prototype id (?)
        hta::VehiclePrototypeInfo* const prototype = hta::VehiclePrototypeInfo::At(
            ObjContainerHooks::GetPrototype(EngineObject::At(vehicle)->GetPrototypeId()));
        if (prototype == nullptr)
        {
            return false;
        }
        const auto names = reinterpret_cast<std::uintptr_t>(&prototype->slotNames);
        const auto begin = EngineMemory::Read<std::uintptr_t>(names + hta::VehiclePrototypeInfo::SlotNamesBegin);
        const auto end = EngineMemory::Read<std::uintptr_t>(names + hta::VehiclePrototypeInfo::SlotNamesEnd);
        constexpr std::uint32_t Size = hta::VehiclePrototypeInfo::SlotNameSize;
        for (std::uintptr_t slot = begin; slot != 0 && slot + Size <= end; slot += Size)
        {
            const auto text = EngineMemory::Read<std::uintptr_t>(slot);
            if (text == 0 || std::strcmp(reinterpret_cast<const char*>(text), slotName) != 0)
            {
                continue;
            }
            if (!hta::ComplexPhysicObj::At(vehicle)->HasSlot(reinterpret_cast<const void*>(slot)))
            {
                return false;
            }
            const auto description =
                reinterpret_cast<std::uintptr_t>(prototype->GetSlotDescription(reinterpret_cast<const void*>(slot)));
            hta::ResourceManager* const resources = hta::ResourceManager::Instance();
            return description != 0 && resources != nullptr &&
                   resources->IsKindOf(hta::PrototypeInfo::At(part)->resourceType,
                                       EngineMemory::Read<std::int32_t>(description + hta::VehiclePrototypeInfo::SlotResource));
        }
        return false;
    }
}
