// truxx/Server/Objects/Monsters/BossArm.h
//
// The game's BossArm (hta.exe: truxx\Server\Objects\Monsters\BossArm.cpp), a VehiclePart.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct BossArm : VehiclePart
    {
        std::byte unknown2A0[0x28];
        std::int32_t heldLoad;  // 0x2C8 boss.arm-held-load (BossArm): the id of the load it holds at its hand, -1: none
        std::byte unknown2CC[0x18];
        std::int32_t explodedLoads;  // 0x2E4 boss.arm-exploded-loads (BossArm): the loads exploded in it in this state (message 9); back to 0 at its CriticalNumExplodedLoads

        BossArm() = delete;
        BossArm(const BossArm&) = delete;
        BossArm& operator=(const BossArm&) = delete;

        static BossArm* At(std::uintptr_t address) { return reinterpret_cast<BossArm*>(address); }

        // boss.arm-hold-load (BossArm), at the running build's address: the held load put at its hand as its animation's frame has it; heldLoad -1 when the load is gone
        void HoldLoad(float step) { EngineTypes::FunctionAt<void(__thiscall*)(BossArm*, float)>(EngineTypes::Address::BossArm_HoldLoad)(this, step); }
    };
#pragma pack(pop)

    static_assert(offsetof(BossArm, heldLoad) == 0x2C8);
    static_assert(offsetof(BossArm, explodedLoads) == 0x2E4);
}
