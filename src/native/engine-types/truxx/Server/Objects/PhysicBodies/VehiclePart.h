// truxx/Server/Objects/PhysicBodies/VehiclePart.h
//
// The game's VehiclePart (hta.exe: truxx\Server\Objects\PhysicBodies\VehiclePart.cpp), a PhysicBody.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/PhysicBodies/PhysicBody.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct VehiclePart : PhysicBody
    {
        std::int32_t modelState;  // 0x128 vehicle-part.model-state (VehiclePart): set from the model instance's first int32 after a change
        std::byte unknown12C[0xB4];
        std::byte healthProperty;  // 0x1E0 workshop.part-health-property (VehiclePart): its health property, a FloatProperty whose value is partHealth (take its address)
        std::byte unknown1E1[0x17];
        float partHealth;  // 0x1F8 workshop.part-health (VehiclePart): its own health
        std::byte unknown1FC[0x34];
        float partMaxHealth;  // 0x230 workshop.part-max-health (VehiclePart)
        std::byte unknown234[0x2C];
        const char* slotName;  // 0x260 complex-physic-obj.part-slot-name (VehiclePart): its slot's name (the first member of a string object): its key in the vehicle's parts
        std::byte unknown264[0x34];
        std::byte* groupsBegin;  // 0x298 vehicle-part.groups-begin (VehiclePart): the first damage group record (float maximum, float health, the broken effect's handle)
        std::byte* groupsEnd;  // 0x29C vehicle-part.groups-end (VehiclePart): past the last record

        VehiclePart() = delete;
        VehiclePart(const VehiclePart&) = delete;
        VehiclePart& operator=(const VehiclePart&) = delete;

        static VehiclePart* At(std::uintptr_t address) { return reinterpret_cast<VehiclePart*>(address); }

        static constexpr std::uint32_t GroupSize = 0xC;  // vehicle-part.group-size (VehiclePart): a damage group record's bytes
        static constexpr std::uint32_t GroupMaximum = 0x0;  // vehicle-part.group-maximum (VehiclePart): record -> float
        static constexpr std::uint32_t GroupHealth = 0x4;  // vehicle-part.group-health (VehiclePart): record -> float

        // vehicle-part.update-model (VehiclePart), at the running build's address: its model made as its model state says (DamageGroup's last step)
        void UpdateModel() { EngineTypes::FunctionAt<void(__thiscall*)(VehiclePart*)>(EngineTypes::Address::VehiclePart_UpdateModel)(this); }
        // vehicle-part.update (VehiclePart), at the running build's address: VehiclePart's own Update (not an override's): PhysicObj's, then the part's
        void VehiclePartUpdate(float step, std::uintptr_t context) { EngineTypes::FunctionAt<void(__thiscall*)(VehiclePart*, float, std::uintptr_t)>(EngineTypes::Address::VehiclePart_VehiclePartUpdate)(this, step, context); }
        // vehicle-part.get-direction (VehiclePart), at the running build's address: the way it faces in the world (a Vector3 into direction); (?) a part's: only a boss arm's turn calls it
        void GetDirection(float* direction) { EngineTypes::FunctionAt<void(__thiscall*)(VehiclePart*, float*)>(EngineTypes::Address::VehiclePart_GetDirection)(this, direction); }
    };
#pragma pack(pop)

    static_assert(offsetof(VehiclePart, modelState) == 0x128);
    static_assert(offsetof(VehiclePart, healthProperty) == 0x1E0);
    static_assert(offsetof(VehiclePart, partHealth) == 0x1F8);
    static_assert(offsetof(VehiclePart, partMaxHealth) == 0x230);
    static_assert(offsetof(VehiclePart, slotName) == 0x260);
    static_assert(offsetof(VehiclePart, groupsBegin) == 0x298);
    static_assert(offsetof(VehiclePart, groupsEnd) == 0x29C);
}
