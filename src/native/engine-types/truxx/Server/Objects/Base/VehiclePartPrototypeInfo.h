// truxx/Server/Objects/Base/VehiclePartPrototypeInfo.h
//
// The game's VehiclePartPrototypeInfo (its source file not named in hta.exe: placed by its family (?)), a PrototypeInfo.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct VehiclePartPrototypeInfo : PrototypeInfo
    {
        std::byte unknown40[0x5C];
        float repairCoefficient;  // 0x9C workshop.chassis-repair-coefficient (VehiclePartPrototypeInfo): RepairCoef

        VehiclePartPrototypeInfo() = delete;
        VehiclePartPrototypeInfo(const VehiclePartPrototypeInfo&) = delete;
        VehiclePartPrototypeInfo& operator=(const VehiclePartPrototypeInfo&) = delete;

        static VehiclePartPrototypeInfo* At(std::uintptr_t address) { return reinterpret_cast<VehiclePartPrototypeInfo*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(VehiclePartPrototypeInfo, repairCoefficient) == 0x9C);
}
