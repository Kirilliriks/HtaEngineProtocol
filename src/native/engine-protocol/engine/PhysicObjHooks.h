// PhysicObjHooks.h
//
// The engine's physics objects (PhysicObj: every object with a physics body - vehicles, chests,
// a vehicle's splinters, breakable objects). Their transform lives only in their main physics
// body, which the engine's own physics moves; nothing of the object's update copies it, so a move
// cannot be caught where the object changes. What can be caught: the physics lays a body that
// lies still to rest (disables it) and wakes it again when something pushes or hits it, and calls
// the object's OnBodyEnabledChanged for both. Its two calls of update-grid-cells (one when the
// body woke, one when it fell asleep) are patched. A watched object (Watch) that is awake is read
// after each of the level's updates (ObjectContainer calls ReportMoves): PhysicsObjectMovedEvent
// when its transform changed, and a last one when it fell asleep. Objects at rest cost nothing.
// A script's placement (the bindings of Lua obj:SetPosition and vehicle:SetGamePositionOnGround, patched) raises
// ScriptObjectPlacedEvent.

#pragma once

#include "EngineProtocolApi.h"
#include "math/MathTypes.h"

#include <cstdint>
#include <map>
#include <string>

namespace Engine
{
    class PhysicObjHooks
    {
    public:
        PhysicObjHooks() = delete;

        // Patches the wake and sleep calls (and the object removal, which ends a watch).
        static bool Install(std::string& errorMessage);
        // Patches Lua obj:SetPosition and vehicle:SetGamePositionOnGround (ScriptObjectPlacedEvent).
        static bool InstallScriptPlacement(std::string& errorMessage);
        // CollisionDamageEvent: a contact's damage worked out from the two bodies' speed
        static bool InstallCollisionDamage(std::string& errorMessage);

        // Starts (watch) or ends watching the object with this id; false (logged) when it is no
        // physics object or the physics could not be patched. Game thread.
        static bool Watch(int objectId, bool watch);

        // Puts the object with this id at position (its world position, as GetPosition gives it)
        // the way the physics objects' own SetPosition does, without what a class adds to it (a
        // resting chest's goes to the ground's height). False (logged) when it is no physics object
        // or has no body. Game thread.
        static bool SetPosition(int objectId, const float* position);
        // Turns the object with this id to rotation (x, y, z, w) and puts it at position, its
        // velocities 0, and with freeze its body put to sleep ([physic-obj] freeze: until something
        // pushes or hits it): a vehicle through its class's own functions (its wheels go with it),
        // any other through the physics objects' own (not what a class adds: a resting chest's
        // position goes to the ground). False when it is no physics object (logged) or has no body
        // (its physics off for now, e.g. a vehicle far from the player's: not logged). Game thread.
        static bool Place(int objectId, const float* position, const float* rotation, bool freeze);
        // The world position of the physics object with this id (GetPosition); without a body, a
        // vehicle hidden by VehicleHooks::SetHidden where it was hidden. False otherwise (no read: the
        // game's GetPosition would crash on it). Game thread.
        static bool GetPosition(int objectId, float* position);
        // Its main body's rotation (x, y, z, w; [physic-obj] get-rotation). False: no such object or no body.
        static bool GetRotation(int objectId, float* rotation);

        // The free place nearest to center for a physics object of this radius, as the engine
        // finds one for the box of a full trunk (Repository::PutIntoChest): center itself when
        // nothing is there, else the first free one on rings of radius, 2 radius, ... up to 100 m
        // in eight world directions; the height stays center's. False (logged) when none within
        // 100 m is free. Game thread, in a level.
        static bool FindFreePlace(const float* center, float radius, float* place);
        // Whether point lies in the model's box of the DummyObject with this id (a script's building),
        // grown by margin on every side, the box turned and placed as the object is. False for any
        // other object, or one without a model yet. Game thread.
        static bool IsInModelBox(int objectId, const float* point, float margin);

        // After the level's update: PhysicsObjectMovedEvent for every watched object that moved
        // or came to rest in it. Game thread.
        static void ReportMoves();

        // The object has its main physics body ([physic-obj] bodies): the engine's GetPosition /
        // GetRotation read it without a check, so an object without one (being made or removed, a
        // vehicle hidden) must not be asked for them.
        static bool HasBody(std::uintptr_t object);
        // Its body's centre, as the game reads it (PhysicObj::GetPosition: it writes 4 floats). Needs a body.
        static Vector3 GetBodyPosition(std::uintptr_t object);

        // The object leaves the object table: its watch ends.
        static void Forget(std::uintptr_t object);
        // A level was unloaded: every watch ends.
        static void ForgetAll() { watched.clear(); }

    private:
        // void __thiscall UpdateGridCells() - at its calls in OnBodyEnabledChanged
        static void __fastcall BodyWoke(std::uintptr_t object, std::uintptr_t unused);
        static void __fastcall BodySlept(std::uintptr_t object, std::uintptr_t unused);
        // int __thiscall (sArgStack& arguments) - Lua obj:SetPosition(position)
        static int __fastcall LuaSetPosition(std::uintptr_t arguments, std::uintptr_t unused);
        // int __thiscall (sArgStack& arguments) - Lua vehicle:SetGamePositionOnGround(position)
        static int __fastcall VehicleLuaSetPositionOnGround(std::uintptr_t arguments, std::uintptr_t unused);
        // ScriptObjectPlacedEvent for the object a binding placed: its argument 0, read as the binding read it (the
        // engine string of its class name, className)
        static void RaiseScriptPlacement(std::uintptr_t arguments, std::uintptr_t className);
        using LuaBindingFunction = int(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);
        static inline LuaBindingFunction originalLuaSetPosition = nullptr;
        // void __fastcall CollisionDamage(a, b (0: none), contact, speed out, damage info, point), ret 0x10
        using CollisionDamageFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t other, std::uintptr_t contact,
                                                          float* speed, std::uintptr_t damageInfo, const float* point);
        static inline CollisionDamageFunction originalCollisionDamage = nullptr;
        static void __fastcall CollisionDamage(std::uintptr_t object, std::uintptr_t other, std::uintptr_t contact,
                                               float* speed, std::uintptr_t damageInfo, const float* point);
        static inline LuaBindingFunction originalVehicleLuaSetPositionOnGround = nullptr;

        struct Watched
        {
            std::uintptr_t object = 0;
            bool awake = false;
            bool cameToRest = false;  // fell asleep since the last event: its last one is due
            float position[3] = {};   // as last reported
            float rotation[4] = {};
        };

        static Watched* FindWatched(std::uintptr_t object);
        static bool IsBodyAwake(std::uintptr_t object);
        static void ReadTransform(std::uintptr_t object, EngineProtocolPhysicsObjectMovedEvent& event);
        static bool HasMoved(const Watched& watchedObject, const EngineProtocolPhysicsObjectMovedEvent& event);

        using UpdateGridCellsFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused);
        static inline UpdateGridCellsFunction originalWokeCall = nullptr;
        static inline UpdateGridCellsFunction originalSleptCall = nullptr;

        static inline std::map<int, Watched> watched;  // by object id (game thread)
    };
}
