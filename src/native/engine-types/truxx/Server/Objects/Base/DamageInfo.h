// truxx/Server/Objects/Base/DamageInfo.h
//
// The game's DamageInfo (its source file not named in hta.exe: placed by its family (?)).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct DamageInfo
    {
        std::int32_t sourceId;  // 0x0 objects.damage-info-source-offset (DamageInfo): what does the damage, -1: none
        std::int32_t damagerId;  // 0x4 objects.damage-info-damager-offset (DamageInfo): what hit: the shell, the blast, a ramming vehicle
        std::byte unknown8[0x8];
        float amount;  // 0x10 objects.damage-info-amount-offset (DamageInfo): before the target's armor
        std::int32_t type;  // 0x14 objects.damage-info-type-offset (DamageInfo)
        const char* partName;  // 0x18 objects.damage-info-part-name-offset (DamageInfo): the hit part's slot name (a string object, its char* first)
        std::byte unknown1C[0x8];
        float hit[9];  // 0x24 objects.damage-info-hit-offset (DamageInfo): the hit point and two directions
        std::int32_t decal;  // 0x48 objects.damage-info-decal-offset (DamageInfo): handed to the hit group's decal

        DamageInfo() = delete;
        DamageInfo(const DamageInfo&) = delete;
        DamageInfo& operator=(const DamageInfo&) = delete;

        static DamageInfo* At(std::uintptr_t address) { return reinterpret_cast<DamageInfo*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t TypeWithoutHitMarks = 0x3;  // objects.damage-type-without-hit-marks (DamageInfo): a type Vehicle::Damage leaves no hit marks for
        static constexpr std::uint32_t Size = 0x4C;  // objects.damage-info-size (DamageInfo): the record's bytes, as the game's own callers hold it
    };
#pragma pack(pop)

    static_assert(offsetof(DamageInfo, sourceId) == 0x0);
    static_assert(offsetof(DamageInfo, damagerId) == 0x4);
    static_assert(offsetof(DamageInfo, amount) == 0x10);
    static_assert(offsetof(DamageInfo, type) == 0x14);
    static_assert(offsetof(DamageInfo, partName) == 0x18);
    static_assert(offsetof(DamageInfo, hit) == 0x24);
    static_assert(offsetof(DamageInfo, decal) == 0x48);
}
