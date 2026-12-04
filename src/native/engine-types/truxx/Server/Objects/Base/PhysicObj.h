// truxx/Server/Objects/Base/PhysicObj.h
//
// The game's PhysicObj (hta.exe: truxx\Server\Objects\Base\PhysicObj.cpp), a Obj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Obj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct dxGeom;

#pragma pack(push, 1)
    struct PhysicObj : Obj
    {
        std::byte unknown78[0x78];
        dxGeom* space;  // 0xF0 physic-obj.space (PhysicObj): its own space (an ODE space is a geom), its bodies' geoms in it; Relink moves it into another
        std::byte unknownF4[0xC];
        void* geometry;  // 0x100 location.geometry (PhysicObj): its collision geometry, a Location's sphere (location.geometry-get-radius reads its Radius)
        std::byte unknown104[0x4];
        std::int32_t physicFlags;  // 0x108 physic-obj.flags (PhysicObj): bit 0: its body is awake; bits 1, 2: read by the grid cells' update
        void* physicsBody;  // 0x10C vehicle.physics-body (PhysicObj): its physics body, null while its physics is off (a vehicle's, a chest's)
        std::int32_t gridCellCount;  // 0x110 physic-obj.grid-cell-count (PhysicObj): the active world grid cells under it
        std::uint8_t awake;  // 0x114 physic-obj.awake (PhysicObj): its main body is enabled
        std::byte unknown115[0x3];
        std::int32_t skin;  // 0x118 physic-obj.skin (PhysicObj): the texture variant
        float hitEffectTime;  // 0x11C physic-obj.hit-effect-time (PhysicObj): seconds since its last hit effect

        PhysicObj() = delete;
        PhysicObj(const PhysicObj&) = delete;
        PhysicObj& operator=(const PhysicObj&) = delete;

        static PhysicObj* At(std::uintptr_t address) { return reinterpret_cast<PhysicObj*>(address); }

        // function table +0x184, physic-obj.function-set-skin (PhysicObj)
        void SetSkin(std::int32_t newSkin) { EngineTypes::Virtual<void(__thiscall*)(PhysicObj*, std::int32_t)>(this, 0x184)(this, newSkin); }
        // function table +0x154, physic-obj.function-freeze (PhysicObj)
        void Freeze() { EngineTypes::Virtual<void(__thiscall*)(PhysicObj*)>(this, 0x154)(this); }
        // function table +0x114, physic-obj.function-set-position (PhysicObj): where the truck deal places a truck
        void SetPosition(const float* position) { EngineTypes::Virtual<void(__thiscall*)(PhysicObj*, const float*)>(this, 0x114)(this, position); }
        // function table +0x118, physic-obj.function-set-rotation (PhysicObj): a quaternion
        void SetRotation(const float* rotation) { EngineTypes::Virtual<void(__thiscall*)(PhysicObj*, const float*)>(this, 0x118)(this, rotation); }
        // function table +0x14C, physic-obj.function-get-linear-velocity (PhysicObj): into out (an aligned float[4]), returned
        const float* GetLinearVelocity(float* out) { return EngineTypes::Virtual<const float*(__thiscall*)(PhysicObj*, float*)>(this, 0x14C)(this, out); }
        // function table +0x150, physic-obj.function-set-linear-velocity (PhysicObj)
        void SetLinearVelocity(const float* velocity) { EngineTypes::Virtual<void(__thiscall*)(PhysicObj*, const float*)>(this, 0x150)(this, velocity); }

        // physic-obj.get-position (PhysicObj), at the running build's address: its body's centre into out, returned; the engine writes 4 floats: give an aligned float[4]; needs a body
        const float* GetPosition(float* out) { return EngineTypes::FunctionAt<const float*(__thiscall*)(PhysicObj*, float*)>(EngineTypes::Address::PhysicObj_GetPosition)(this, out); }
        // physic-obj.get-rotation (PhysicObj), at the running build's address: its body's quaternion (x, y, z, w) into out, returned: an aligned float[4]; needs a body
        const float* GetRotation(float* out) { return EngineTypes::FunctionAt<const float*(__thiscall*)(PhysicObj*, float*)>(EngineTypes::Address::PhysicObj_GetRotation)(this, out); }
        // physic-obj.get-angular-velocity (PhysicObj), at the running build's address: its main body's, into out (an aligned float[4]), returned
        const float* GetAngularVelocity(float* out) { return EngineTypes::FunctionAt<const float*(__thiscall*)(PhysicObj*, float*)>(EngineTypes::Address::PhysicObj_GetAngularVelocity)(this, out); }
        // physic-obj.set-angular-velocity (PhysicObj), at the running build's address: its main body's
        void SetAngularVelocity(const float* velocity) { EngineTypes::FunctionAt<void(__thiscall*)(PhysicObj*, const float*)>(EngineTypes::Address::PhysicObj_SetAngularVelocity)(this, velocity); }
        // physic-obj.set-position (PhysicObj), at the running build's address: PhysicObj's own SetPosition, not the function table's: an override (a Vehicle's, which moves its wheels too) is not taken
        void SetPositionBase(const float* position) { EngineTypes::FunctionAt<void(__thiscall*)(PhysicObj*, const float*)>(EngineTypes::Address::PhysicObj_SetPositionBase)(this, position); }
        // physic-obj.set-rotation (PhysicObj), at the running build's address: PhysicObj's own SetRotation (see SetPositionBase)
        void SetRotationBase(const float* rotation) { EngineTypes::FunctionAt<void(__thiscall*)(PhysicObj*, const float*)>(EngineTypes::Address::PhysicObj_SetRotationBase)(this, rotation); }
        // physic-obj.set-linear-velocity (PhysicObj), at the running build's address: PhysicObj's own SetLinearVelocity (see SetPositionBase)
        void SetLinearVelocityBase(const float* velocity) { EngineTypes::FunctionAt<void(__thiscall*)(PhysicObj*, const float*)>(EngineTypes::Address::PhysicObj_SetLinearVelocityBase)(this, velocity); }
        // physic-obj.update (PhysicObj), at the running build's address: PhysicObj's own Update (not an override's)
        void PhysicObjUpdate(float step, std::uintptr_t context) { EngineTypes::FunctionAt<void(__thiscall*)(PhysicObj*, float, std::uintptr_t)>(EngineTypes::Address::PhysicObj_PhysicObjUpdate)(this, step, context); }
    };
#pragma pack(pop)

    static_assert(offsetof(PhysicObj, space) == 0xF0);
    static_assert(offsetof(PhysicObj, geometry) == 0x100);
    static_assert(offsetof(PhysicObj, physicFlags) == 0x108);
    static_assert(offsetof(PhysicObj, physicsBody) == 0x10C);
    static_assert(offsetof(PhysicObj, gridCellCount) == 0x110);
    static_assert(offsetof(PhysicObj, awake) == 0x114);
    static_assert(offsetof(PhysicObj, skin) == 0x118);
    static_assert(offsetof(PhysicObj, hitEffectTime) == 0x11C);
}
