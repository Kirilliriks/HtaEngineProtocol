// EnginePhysicObject.h
//
// An object with a physics body (PhysicObj: vehicles, chests, a vehicle's splinters, breakable
// objects, ...). Its position and rotation live in its body, which the engine's physics moves;
// the physics lays a body that lies still to rest and wakes it when something pushes or hits it.
// A watched object raises PhysicsObjectMovedEvent after every level update in which it moved, and
// a last one (moving 0) when it comes to rest. Used through a pointer, see EngineObject.

#pragma once

#include "EngineProtocol.h"
#include "math/MathTypes.h"
#include "objects/EngineObject.h"
#include "truxx/Server/Objects/Base/SimplePhysicObj.h"

#include <cstdint>
#include <optional>

class EnginePhysicObject : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::PhysicObj;

    // The physics object with this id; null when there is none or it is not one.
    static EnginePhysicObject* Find(int objectId) { return FindAs<EnginePhysicObject>(objectId); }

    // Starts (watch) or ends PhysicsObjectMovedEvent for it; it ends by itself with the object.
    // False when its moves cannot be followed (logged).
    bool WatchMoves(bool watch) const
    {
        return EngineProtocol::GetApi().WatchPhysicsObject(GetId(), watch ? 1 : 0) != 0;
    }

    // false: it collides with nothing (no contact is made with it: it neither pushes nor is pushed, and lies
    // where it is placed); true: as the game makes it. The id stays so until set back.
    bool SetSolid(bool solid) const
    {
        return EngineProtocol::GetApi().SetPhysicsObjectSolid(GetId(), solid ? 1 : 0) != 0;
    }

    // Its world position, as Lua GetPosition gives it; a vehicle hidden by SetVehicleHidden (no body)
    // where it was hidden. Nothing when it has no body to read it from.
    std::optional<Vector3> GetPosition() const
    {
        float values[3] = {};
        if (EngineProtocol::GetApi().GetPhysicsObjectPosition(GetId(), values) == 0)
        {
            return std::nullopt;
        }
        return Vector3{values[0], values[1], values[2]};
    }

    // Its rotation (its main body's, as Lua GetRotation gives it). Nothing when it has no body.
    std::optional<Quaternion> GetRotation() const
    {
        float values[4] = {};
        if (EngineProtocol::GetApi().GetPhysicsObjectRotation(GetId(), values) == 0)
        {
            return std::nullopt;
        }
        return Quaternion{values[0], values[1], values[2], values[3]};
    }

    // Puts it at position (its world position, as Lua GetPosition gives it) without what its class
    // adds to that (Lua SetPosition puts a resting chest's centre on the ground). False when it has
    // no body.
    bool SetPosition(const Vector3& position) const
    {
        const float values[3] = {position.x, position.y, position.z};
        return EngineProtocol::GetApi().SetPhysicsObjectPosition(GetId(), values) != 0;
    }

    // Turns it to rotation and puts it at position, still (its velocities 0); freeze: its body put
    // to sleep until something pushes or hits it. A vehicle's wheels go with it; a resting chest
    // stays at position (not put on the ground). False when it has no body.
    bool Place(const Vector3& position, const Quaternion& rotation, bool freeze) const
    {
        const float place[3] = {position.x, position.y, position.z};
        const float turn[4] = {rotation.x, rotation.y, rotation.z, rotation.w};
        return EngineProtocol::GetApi().PlacePhysicsObject(GetId(), place, turn, freeze ? 1 : 0) != 0;
    }

    // The free place nearest to center for a physics object of this radius, by the game's search
    // for the box a full trunk drops by its truck, buildings and other static geometry counting
    // too: center when nothing is there, else on rings of radius, 2 radius, ... up to 100 m in
    // eight world directions, at center's height. False when nothing within 100 m is free (logged
    // by EngineProtocol).
    static bool FindFreePlace(const Vector3& center, float radius, Vector3& place)
    {
        const float values[3] = {center.x, center.y, center.z};
        float found[3] = {};
        if (EngineProtocol::GetApi().FindFreePlace(values, radius, found) == 0)
        {
            return false;
        }
        place = {found[0], found[1], found[2]};
        return true;
    }

    // Whether point lies in the model's box of the DummyObject with that id (a script's building),
    // grown by margin, turned and placed as the object is: a truck's place under a building a script
    // just placed (ScriptObjectPlacedEvent). The search above does not see such buildings.
    static bool IsInModelBox(int objectId, const Vector3& point, float margin)
    {
        const float values[3] = {point.x, point.y, point.z};
        return EngineProtocol::GetApi().IsInObjectModelBox(objectId, values, margin) != 0;
    }

    // Its dead timer: the game removes it when the timer runs out (a vehicle's splinters and lost wheels 60 s after
    // they flew off, not while they are on the screen). The seconds left; nothing when no timer runs. Only a
    // SimplePhysicObj has one: another physics object (a vehicle) keeps other fields at its place.
    std::optional<float> GetDeadTimer() const
    {
        if (!IsKindOf(EngineClasses::SimplePhysicObj))
        {
            return std::nullopt;
        }
        const hta::SimplePhysicObj& object = *hta::SimplePhysicObj::At(GetAddress());
        if (object.deadTimerOn == 0)
        {
            return std::nullopt;
        }
        return object.deadTimer;
    }
    // The seconds left of its running timer.
    void SetDeadTimer(float seconds)
    {
        if (IsKindOf(EngineClasses::SimplePhysicObj))
        {
            hta::SimplePhysicObj::At(GetAddress())->deadTimer = seconds;
        }
    }
    // Its timer stops: the game never removes it by itself.
    void StopDeadTimer()
    {
        if (IsKindOf(EngineClasses::SimplePhysicObj))
        {
            hta::SimplePhysicObj::At(GetAddress())->deadTimerOn = 0;
        }
    }
};
