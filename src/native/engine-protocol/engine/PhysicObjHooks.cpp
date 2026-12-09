// PhysicObjHooks.cpp

#include "engine/PhysicObjHooks.h"

#include "protocol/Protocol.h"
#include "truxx/engine/script/sArgStack.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/engine/ode/sources/contact.h"
#include "engine/ObjContainerHooks.h"
#include "engine/VehicleHooks.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <iterator>
#include <vector>

namespace Engine
{
    namespace
    {
        // a move smaller than this (metres; for the rotation: of a quaternion component) since the
        // last event is none: a body at rest jitters a little before the physics lays it still
        constexpr float MovedDistance = 0.001f;
        constexpr float TurnedAmount = 0.0001f;

        // bool __fastcall FindFreePlace(const Vector3* center, bool, float radius, Vector3* place,
        // bool check, bool staticGeometry, const std::set<int>* only), ret 0x14
        using FindFreePlaceFunction = bool(__fastcall*)(const float* center, std::uintptr_t unused, float radius,
                                                        float* place, std::uint32_t check, std::uint32_t staticGeometry,
                                                        const void* only);

        // The engine's std::set<int> (MSVC: a tree whose head node is its own parent and children,
        // flagged nil): FindFreePlace's "only these objects" filter, empty (every object counts).
        // The engine only reads it.
        struct EmptyIntSet
        {
            struct Node
            {
                const Node* left;
                const Node* parent;
                const Node* right;
                std::int32_t value;
                std::uint8_t colour;
                std::uint8_t isNil;
                std::uint8_t padding[2];
            };
            std::uint32_t comparator = 0;
            const Node* head = nullptr;
            std::uint32_t size = 0;
        };

        bool Differs(const float* first, const float* second, int count, float tolerance)
        {
            for (int index = 0; index < count; ++index)
            {
                const float difference = first[index] - second[index];
                if (difference > tolerance || difference < -tolerance)
                {
                    return true;
                }
            }
            return false;
        }
    }

    bool PhysicObjHooks::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return ObjContainerHooks::InstallUpdate(errorMessage) && ObjContainerHooks::InstallRemoval(errorMessage) &&
               CodePatcher::InstallCall(hooks.physicObjectWokeCall, &BodyWoke, originalWokeCall, errorMessage) &&
               CodePatcher::InstallCall(hooks.physicObjectSleptCall, &BodySlept, originalSleptCall, errorMessage);
    }

    bool PhysicObjHooks::Watch(int objectId, bool watch)
    {
        if (!watch)
        {
            watched.erase(objectId);
            return true;
        }
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj))
        {
            Log::Write("physics objects: object {} is no physics object", objectId);
            return false;
        }
        if (std::string errorMessage; !Install(errorMessage))
        {
            Log::Write("physics objects: their moves cannot be followed: {}", errorMessage);
            return false;
        }
        Watched& watchedObject = watched[objectId];
        if (watchedObject.object == object)
        {
            return true;  // watched already
        }
        watchedObject = {object, HasBody(object) && IsBodyAwake(object), false};
        if (HasBody(object))
        {
            EngineProtocolPhysicsObjectMovedEvent event{};
            ReadTransform(object, event);
            std::copy(std::begin(event.position), std::end(event.position), watchedObject.position);
            std::copy(std::begin(event.rotation), std::end(event.rotation), watchedObject.rotation);
        }
        return true;
    }

    bool PhysicObjHooks::SetPosition(int objectId, const float* position)
    {
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj) || !HasBody(object))
        {
            Log::Write("physics objects: object {} is no physics object with a body", objectId);
            return false;
        }
        hta::PhysicObj::At(object)->SetPositionBase(position);
        return true;
    }

    bool PhysicObjHooks::Place(int objectId, const float* position, const float* rotation, bool freeze)
    {
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj))
        {
            Log::Write("physics objects: object {} is no physics object", objectId);
            return false;
        }
        if (!HasBody(object))
        {
            return false;  // its physics is off for now (a vehicle far from the player's): no log, it is usual
        }
        // a vehicle by its function table (its setters move its wheels too), any other by PhysicObj's own
        hta::PhysicObj& game = *hta::PhysicObj::At(object);
        const bool vehicle = EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle);
        const float still[3] = {};
        if (vehicle)
        {
            game.SetRotation(rotation);
            game.SetPosition(position);
            game.SetLinearVelocity(still);
        }
        else
        {
            game.SetRotationBase(rotation);
            game.SetPositionBase(position);
            game.SetLinearVelocityBase(still);
        }
        game.SetAngularVelocity(still);
        // A vehicle's wheels are physics objects of their own: the vehicle's setters move them with it but leave their
        // own velocities, so a wheel kept its spin (frozen, it never slows down) and its contact with the ground makes
        // the wheel's hit effects and sounds from that spin.
        if (vehicle)
        {
            const hta::Vehicle& truck = *hta::Vehicle::At(object);
            for (const std::byte* entry = truck.wheelsBegin; entry != nullptr && entry < truck.wheelsEnd;
                 entry += hta::Vehicle::WheelEntrySize)
            {
                const auto wheel = EngineMemory::Read<std::uintptr_t>(reinterpret_cast<std::uintptr_t>(entry) +
                                                                      hta::Vehicle::WheelEntryObject);
                if (wheel != 0 && EngineObject::At(wheel)->IsKindOf(EngineClasses::PhysicObj) && HasBody(wheel))
                {
                    hta::PhysicObj::At(wheel)->SetLinearVelocityBase(still);
                    hta::PhysicObj::At(wheel)->SetAngularVelocity(still);
                }
            }
        }
        if (freeze)
        {
            game.Freeze();
        }
        return true;
    }

    bool PhysicObjHooks::GetPosition(int objectId, float* position)
    {
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj))
        {
            return false;
        }
        if (!HasBody(object))
        {
            return VehicleHooks::GetHiddenPosition(object, position);  // a truck in a town: where it was hidden
        }
        const Vector3 read = GetBodyPosition(object);
        position[0] = read.x;
        position[1] = read.y;
        position[2] = read.z;
        return true;
    }

    Vector3 PhysicObjHooks::GetBodyPosition(std::uintptr_t object)
    {
        alignas(16) float read[4] = {};
        hta::PhysicObj::At(object)->GetPosition(read);
        return {read[0], read[1], read[2]};
    }

    bool PhysicObjHooks::GetRotation(int objectId, float* rotation)
    {
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::PhysicObj) || !HasBody(object))
        {
            return false;
        }
        alignas(16) float read[4] = {};
        hta::PhysicObj::At(object)->GetRotation(read);
        std::copy(read, read + 4, rotation);
        return true;
    }

    bool PhysicObjHooks::FindFreePlace(const float* center, float radius, float* place)
    {
        static EmptyIntSet::Node head{};
        head = {&head, &head, &head, 0, 1, 1, {}};
        static EmptyIntSet only;
        only.head = &head;
        float found[3] = {center[0], center[1], center[2]};
        // the world's static geometry (buildings, rocks) counts too, not only the physics objects:
        // a truck or a box placed inside a building is pushed out of it, or crushed
        if (!reinterpret_cast<FindFreePlaceFunction>(Protocol::Get().physicObject.findFreePlace)(center, 0, radius, found,
                                                                                                  0, 1, &only))
        {
            Log::Write("physics objects: no free place of radius {} within 100 m of ({}, {}, {})", radius, center[0],
                       center[1], center[2]);
            return false;
        }
        std::copy(std::begin(found), std::end(found), place);
        return true;
    }

    bool PhysicObjHooks::IsInModelBox(int objectId, const float* point, float margin)
    {
        const Protocol& data = Protocol::Get();
        const Protocol::DummyObject& layout = data.dummyObject;
        const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
        if (object == 0 || layout.modelHolder == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::DummyObject) ||
            !HasBody(object))
        {
            return false;
        }
        const auto holder = EngineMemory::Read<std::uintptr_t>(object + layout.modelHolder);
        if (holder == 0)
        {
            return false;
        }
        using GetNodeFunction = std::uintptr_t(__fastcall*)(std::uintptr_t holder, std::uintptr_t unused);
        const std::uintptr_t node = reinterpret_cast<GetNodeFunction>(
            EngineMemory::Read<std::uintptr_t>(EngineMemory::Read<std::uintptr_t>(holder) + layout.modelNodeFunction))(holder, 0);
        if (node == 0)
        {
            return false;  // no model yet
        }
        alignas(16) float position[4] = {};  // the engine writes 4
        alignas(16) float rotation[4] = {};  // x, y, z, w
        hta::PhysicObj::At(object)->GetPosition(position);
        hta::PhysicObj::At(object)->GetRotation(rotation);
        // the point in the object's own space: turned back by the rotation's inverse
        const float offset[3] = {point[0] - position[0], point[1] - position[1], point[2] - position[2]};
        const float axis[3] = {-rotation[0], -rotation[1], -rotation[2]};
        const float twice[3] = {2.0f * (axis[1] * offset[2] - axis[2] * offset[1]),
                                2.0f * (axis[2] * offset[0] - axis[0] * offset[2]),
                                2.0f * (axis[0] * offset[1] - axis[1] * offset[0])};
        const float local[3] = {offset[0] + rotation[3] * twice[0] + (axis[1] * twice[2] - axis[2] * twice[1]),
                                offset[1] + rotation[3] * twice[1] + (axis[2] * twice[0] - axis[0] * twice[2]),
                                offset[2] + rotation[3] * twice[2] + (axis[0] * twice[1] - axis[1] * twice[0])};
        for (int index = 0; index < 3; ++index)
        {
            const float low = EngineMemory::Read<float>(node + layout.boxMin + index * sizeof(float)) - margin;
            const float high = EngineMemory::Read<float>(node + layout.boxMax + index * sizeof(float)) + margin;
            if (local[index] < low || local[index] > high)
            {
                return false;
            }
        }
        return true;
    }

    bool PhysicObjHooks::InstallScriptPlacement(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return (originalLuaSetPosition != nullptr ||
                CodePatcher::Install(hooks.luaSetPosition, &LuaSetPosition, originalLuaSetPosition, errorMessage)) &&
               (originalVehicleLuaSetPositionOnGround != nullptr ||
                CodePatcher::Install(hooks.vehicleLuaSetPositionOnGround, &VehicleLuaSetPositionOnGround,
                                     originalVehicleLuaSetPositionOnGround, errorMessage));
    }

    bool PhysicObjHooks::InstallCollisionDamage(std::string& errorMessage)
    {
        return originalCollisionDamage != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.collisionDamage, &CollisionDamage, originalCollisionDamage,
                                    errorMessage);
    }

    // The damage reads each body's velocity at the contact's point (the body's linear and angular velocity): a
    // velocity a listener sets is the body's for that read alone, then its own again for the physics' contact.
    void __fastcall PhysicObjHooks::CollisionDamage(std::uintptr_t object, std::uintptr_t other, std::uintptr_t contact,
                                                    float* speed, std::uintptr_t damageInfo, const float* point)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_CollisionDamage) || object == 0 || !HasBody(object) ||
            (other != 0 && !HasBody(other)))
        {
            originalCollisionDamage(object, other, contact, speed, damageInfo, point);
            return;
        }
        const hta::dContact& touch = *hta::dContact::At(contact);
        EngineProtocolCollisionDamageEvent event{};
        event.objectId = EngineObject::At(object)->GetId();
        event.object = reinterpret_cast<void*>(object);
        event.otherObjectId = other != 0 ? EngineObject::At(other)->GetId() : -1;
        event.other = reinterpret_cast<void*>(other);
        std::copy_n(touch.position, 3, event.point);
        std::copy_n(touch.normal, 3, event.normal);
        alignas(16) float own[4]{};
        alignas(16) float others[4]{};
        hta::PhysicObj::At(object)->GetLinearVelocity(own);
        std::copy_n(own, 3, event.linearVelocity);
        if (other != 0)
        {
            hta::PhysicObj::At(other)->GetLinearVelocity(others);
            std::copy_n(others, 3, event.otherLinearVelocity);
        }
        EventDispatcher::Dispatch(EngineProtocolEvent_CollisionDamage, &event);
        const bool setOwn = event.setVelocity != 0;
        const bool setOther = other != 0 && event.setOtherVelocity != 0;
        if (setOwn)
        {
            hta::PhysicObj::At(object)->SetLinearVelocityBase(event.linearVelocity);
        }
        if (setOther)
        {
            hta::PhysicObj::At(other)->SetLinearVelocityBase(event.otherLinearVelocity);
        }
        originalCollisionDamage(object, other, contact, speed, damageInfo, point);
        if (setOwn)
        {
            hta::PhysicObj::At(object)->SetLinearVelocityBase(own);
        }
        if (setOther)
        {
            hta::PhysicObj::At(other)->SetLinearVelocityBase(others);
        }
    }

    int __fastcall PhysicObjHooks::LuaSetPosition(std::uintptr_t arguments, std::uintptr_t unused)
    {
        const int result = originalLuaSetPosition(arguments, unused);
        RaiseScriptPlacement(arguments, Protocol::Get().luaArguments.physicObjClassName);
        return result;
    }

    int __fastcall PhysicObjHooks::VehicleLuaSetPositionOnGround(std::uintptr_t arguments, std::uintptr_t unused)
    {
        const int result = originalVehicleLuaSetPositionOnGround(arguments, unused);
        RaiseScriptPlacement(arguments, Protocol::Get().luaArguments.vehicleClassName);
        return result;
    }

    void PhysicObjHooks::RaiseScriptPlacement(std::uintptr_t arguments, std::uintptr_t className)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_ScriptObjectPlaced) || className == 0)
        {
            return;
        }
        const auto object = reinterpret_cast<std::uintptr_t>(
            hta::sArgStack::At(arguments)->GetObj(0, reinterpret_cast<const char*>(className)));
        if (object == 0 || !HasBody(object))
        {
            return;
        }
        EngineProtocolScriptObjectPlacedEvent event{};
        event.objectId = EngineObject::At(object)->GetId();
        event.object = reinterpret_cast<void*>(object);
        const Vector3 position = GetBodyPosition(object);
        event.position[0] = position.x;
        event.position[1] = position.y;
        event.position[2] = position.z;
        EventDispatcher::Dispatch(EngineProtocolEvent_ScriptObjectPlaced, &event);
    }

    void PhysicObjHooks::Forget(std::uintptr_t object)
    {
        if (!watched.empty() && object != 0)
        {
            std::erase_if(watched, [object](const auto& entry) { return entry.second.object == object; });
        }
    }

    // Inside the physics (a step laid the body still, a push or a hit woke it): only marked here,
    // reported after the level's update.
    void __fastcall PhysicObjHooks::BodyWoke(std::uintptr_t object, std::uintptr_t unused)
    {
        originalWokeCall(object, unused);
        if (Watched* const watchedObject = FindWatched(object); watchedObject != nullptr)
        {
            watchedObject->awake = true;
            watchedObject->cameToRest = false;
        }
    }

    void __fastcall PhysicObjHooks::BodySlept(std::uintptr_t object, std::uintptr_t unused)
    {
        originalSleptCall(object, unused);
        if (Watched* const watchedObject = FindWatched(object); watchedObject != nullptr)
        {
            watchedObject->awake = false;
            watchedObject->cameToRest = true;
        }
    }

    PhysicObjHooks::Watched* PhysicObjHooks::FindWatched(std::uintptr_t object)
    {
        if (watched.empty())
        {
            return nullptr;
        }
        const auto found = watched.find(EngineObject::At(object)->GetId());
        return found != watched.end() && found->second.object == object ? &found->second : nullptr;
    }

    void PhysicObjHooks::ReportMoves()
    {
        if (watched.empty() || !EventDispatcher::HasListeners(EngineProtocolEvent_PhysicsObjectMoved))
        {
            return;
        }
        // a listener may watch more objects or end watches: the ids of this update first
        std::vector<int> objectIds;
        for (const auto& [objectId, watchedObject] : watched)
        {
            if (watchedObject.awake || watchedObject.cameToRest)
            {
                objectIds.push_back(objectId);
            }
        }
        for (const int objectId : objectIds)
        {
            const auto found = watched.find(objectId);
            if (found == watched.end())
            {
                continue;
            }
            Watched& watchedObject = found->second;
            if (ObjContainerHooks::FindObject(objectId) != watchedObject.object)
            {
                watched.erase(found);
                continue;
            }
            if (!HasBody(watchedObject.object))
            {
                continue;  // its physics is off (a vehicle far away): nothing moves it
            }
            EngineProtocolPhysicsObjectMovedEvent event{};
            event.objectId = objectId;
            event.object = reinterpret_cast<void*>(watchedObject.object);
            ReadTransform(watchedObject.object, event);
            const bool cameToRest = watchedObject.cameToRest;
            if (!cameToRest && !HasMoved(watchedObject, event))
            {
                continue;
            }
            std::copy(std::begin(event.position), std::end(event.position), watchedObject.position);
            std::copy(std::begin(event.rotation), std::end(event.rotation), watchedObject.rotation);
            watchedObject.cameToRest = false;
            event.moving = cameToRest ? 0 : 1;
            EventDispatcher::Dispatch(EngineProtocolEvent_PhysicsObjectMoved, &event);
        }
    }

    bool PhysicObjHooks::HasBody(std::uintptr_t object)
    {
        const auto bodies = EngineMemory::Read<std::uintptr_t>(object + Protocol::Get().physicObject.bodies);
        return bodies != 0 && EngineMemory::Read<std::uintptr_t>(bodies) != 0;
    }

    bool PhysicObjHooks::IsBodyAwake(std::uintptr_t object)
    {
        const Protocol::PhysicObject& layout = Protocol::Get().physicObject;
        const auto body = EngineMemory::Read<std::uintptr_t>(EngineMemory::Read<std::uintptr_t>(object + layout.bodies));
        return (EngineMemory::Read<std::uint32_t>(body + layout.bodyFlags) & layout.bodyDisabledFlag) == 0;
    }

    // As Lua GetPosition / GetRotation / GetLinearVelocity / GetAngularVelocity give them (the
    // object must have a body).
    void PhysicObjHooks::ReadTransform(std::uintptr_t object, EngineProtocolPhysicsObjectMovedEvent& event)
    {
        // through one aligned buffer: the engine writes 4 floats, the event's vectors hold 3 (moving follows)
        hta::PhysicObj& game = *hta::PhysicObj::At(object);
        alignas(16) float read[4] = {};
        std::copy_n(game.GetPosition(read), 3, event.position);
        std::copy_n(game.GetRotation(read), 4, event.rotation);
        std::copy_n(game.GetLinearVelocity(read), 3, event.linearVelocity);
        std::copy_n(game.GetAngularVelocity(read), 3, event.angularVelocity);
    }

    bool PhysicObjHooks::HasMoved(const Watched& watchedObject, const EngineProtocolPhysicsObjectMovedEvent& event)
    {
        return Differs(event.position, watchedObject.position, 3, MovedDistance) ||
               Differs(event.rotation, watchedObject.rotation, 4, TurnedAmount);
    }
}
