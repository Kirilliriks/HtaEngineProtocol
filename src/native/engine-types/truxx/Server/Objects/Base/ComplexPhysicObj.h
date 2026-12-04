// truxx/Server/Objects/Base/ComplexPhysicObj.h
//
// The game's ComplexPhysicObj (hta.exe: truxx\Server\Objects\Base\ComplexPhysicObj.cpp), a PhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct VehiclePart;
    struct VehiclePartNode;

#pragma pack(push, 1)
    struct ComplexPhysicObj : PhysicObj
    {
        std::byte unknown120[0x4];
        VehiclePartNode* parts;  // 0x124 vehicle.parts (ComplexPhysicObj): head node of the parts tree (slot name -> VehiclePart*)
        std::byte unknown128[0xC];
        std::uint8_t contourShown;  // 0x134 complex-physic-obj.contour-shown (ComplexPhysicObj): its target contour drawn

        ComplexPhysicObj() = delete;
        ComplexPhysicObj(const ComplexPhysicObj&) = delete;
        ComplexPhysicObj& operator=(const ComplexPhysicObj&) = delete;

        static ComplexPhysicObj* At(std::uintptr_t address) { return reinterpret_cast<ComplexPhysicObj*>(address); }

        // function table +0x1A4, complex-physic-obj.take-off-part-function (ComplexPhysicObj): the part into the slot (slotName: a name object, its char* first); a null part takes the slot's off; on a Vehicle through [hooks] vehicle-set-part
        void SetPart(const void* slotName, VehiclePart* part, std::int32_t flag) { EngineTypes::Virtual<void(__thiscall*)(ComplexPhysicObj*, const void*, VehiclePart*, std::int32_t)>(this, 0x1A4)(this, slotName, part, flag); }

        // complex-physic-obj.has-slot (ComplexPhysicObj), at the running build's address: the slot (an engine string) is one of its own now
        bool HasSlot(const void* slotName) { return EngineTypes::FunctionAt<bool(__thiscall*)(ComplexPhysicObj*, const void*)>(EngineTypes::Address::ComplexPhysicObj_HasSlot)(this, slotName); }
        // complex-physic-obj.find-part (ComplexPhysicObj), at the running build's address: the part in a slot (slotName: a name object, its char* first); null: none
        VehiclePart* FindPart(const void* slotName) { return EngineTypes::FunctionAt<VehiclePart*(__thiscall*)(ComplexPhysicObj*, const void*)>(EngineTypes::Address::ComplexPhysicObj_FindPart)(this, slotName); }
        // complex-physic-obj.hide-contour (ComplexPhysicObj), at the running build's address
        void HideContour() { EngineTypes::FunctionAt<void(__thiscall*)(ComplexPhysicObj*)>(EngineTypes::Address::ComplexPhysicObj_HideContour)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ComplexPhysicObj, parts) == 0x124);
    static_assert(offsetof(ComplexPhysicObj, contourShown) == 0x134);
}
