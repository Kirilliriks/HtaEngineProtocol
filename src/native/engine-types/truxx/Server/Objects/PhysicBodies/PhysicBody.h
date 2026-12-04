// truxx/Server/Objects/PhysicBodies/PhysicBody.h
//
// The game's PhysicBody (hta.exe: truxx\Server\Objects\PhysicBodies\PhysicBody.cpp), a Obj.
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
    struct Geom;
    struct PhysicObj;
    struct SgNode;

#pragma pack(push, 1)
    struct PhysicBody : Obj
    {
        std::byte unknown78[0x9C];
        Geom** geoms;  // 0x114 gun.body-geoms (PhysicBody): its geoms, a vector's begin ([0] the first; a VehiclePart's SaveToXml writes it as Geom)
        std::byte unknown118[0xC];
        SgNode* modelNode;  // 0x124 vehicle-part.model-node (PhysicBody): its model's scene node (its SetSkin, 0x00616940, queries it); a vehicle part's an SgAnimatedModelNode

        PhysicBody() = delete;
        PhysicBody(const PhysicBody&) = delete;
        PhysicBody& operator=(const PhysicBody&) = delete;

        static PhysicBody* At(std::uintptr_t address) { return reinterpret_cast<PhysicBody*>(address); }

        // target-info.picked-object-id (PhysicBody), at the running build's address: the PhysicObj it belongs to (the collision near callback's owner of a geom's PhysicBody)
        PhysicObj* GetOwner() { return EngineTypes::FunctionAt<PhysicObj*(__thiscall*)(PhysicBody*)>(EngineTypes::Address::PhysicBody_GetOwner)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(PhysicBody, geoms) == 0x114);
    static_assert(offsetof(PhysicBody, modelNode) == 0x124);
}
