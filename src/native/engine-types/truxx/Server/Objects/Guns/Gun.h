// truxx/Server/Objects/Guns/Gun.h
//
// The game's Gun (hta.exe: truxx\Server\Objects\Guns\Gun.cpp), a VehiclePart.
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
    struct Gun : VehiclePart
    {
        std::byte unknown2A0[0x38];
        std::int32_t targetObject;  // 0x2D8 gun.target-object (Gun): object id its rockets take, -1: none (saved as TargetId)
        float damage;  // 0x2DC gun.gun-damage (Gun): its prototype's Damage with its affixes
        std::byte unknown2E0[0x8];
        float timeSinceShot;  // 0x2E8 gun.time-since-shot (Gun): seconds since the last shot
        std::uint8_t firing;  // 0x2EC gun.firing (Gun): saved as IsFiring
        std::byte unknown2ED[0x3];
        std::int32_t shellPrototypeId;  // 0x2F0 gun.shell-prototype-id (Gun): -1: none
        std::byte unknown2F4[0x4];
        float firingRate;  // 0x2F8 gun.firing-rate (Gun): rounds per minute: a shot needs timeSinceShot >= 60 / it
        float firingRange;  // 0x2FC gun.firing-range (Gun): metres
        std::byte unknown300[0x8];
        std::int32_t chargeSize;  // 0x308 gun.charge-size (Gun): shells in a full charge
        std::byte unknown30C[0x8];
        std::int32_t shellsInPool;  // 0x314 gun.shells-in-pool (Gun): saved as ShellsInPool
        std::int32_t chargeState;  // 0x318 gun.charge-state (Gun): 0 ready, 1 recharging (saved as ChargeState)
        float rechargingTime;  // 0x31C gun.recharging-time (Gun): saved as CurrentReChargingTime
        std::int32_t shellsInCharge;  // 0x320 gun.shells-in-charge (Gun): saved as ShellsInCurrentCharge

        Gun() = delete;
        Gun(const Gun&) = delete;
        Gun& operator=(const Gun&) = delete;

        static Gun* At(std::uintptr_t address) { return reinterpret_cast<Gun*>(address); }

        static constexpr std::int32_t RechargingState = 0x1;  // gun.charge-state-recharging (Gun): chargeState while it recharges

        // function table +0x168, gun.set-target-function (Gun)
        void SetTarget(const float* point, float step) { EngineTypes::Virtual<void(__thiscall*)(Gun*, const float*, float)>(this, 0x168)(this, point, step); }
        // function table +0x170, gun.set-firing-function (Gun)
        bool SetFiring(bool on) { return EngineTypes::Virtual<bool(__thiscall*)(Gun*, bool)>(this, 0x170)(this, on); }
        // function table +0x198, gun.shoot-function (Gun)
        void Shoot() { EngineTypes::Virtual<void(__thiscall*)(Gun*)>(this, 0x198)(this); }

        // gun.can-shoot (Gun), at the running build's address: ready (charge-state 0) with shells in its charge
        bool CanShoot() { return EngineTypes::FunctionAt<bool(__thiscall*)(Gun*)>(EngineTypes::Address::Gun_CanShoot)(this); }
        // hooks.gun-try-shoot (Gun), at the running build's address: a shot when it can: through EngineProtocol's patch, which tells of it
        bool TryShoot() { return EngineTypes::FunctionAt<bool(__thiscall*)(Gun*)>(EngineTypes::Address::Gun_TryShoot)(this); }
        // gun.gun-muzzle-point (Gun), at the running build's address: the current barrel's muzzle (4 floats written)
        float* GetMuzzlePoint(float* out) { return EngineTypes::FunctionAt<float*(__thiscall*)(Gun*, float*)>(EngineTypes::Address::Gun_GetMuzzlePoint)(this, out); }
        // gun.barrel-direction (Gun), at the running build's address: the current barrel's forward axis (4 floats written)
        float* GetBarrelDirection(float* out) { return EngineTypes::FunctionAt<float*(__thiscall*)(Gun*, float*)>(EngineTypes::Address::Gun_GetBarrelDirection)(this, out); }
        // gun.set-target-object (Gun), at the running build's address: targetObject
        void SetTargetObject(std::int32_t objectId) { EngineTypes::FunctionAt<void(__thiscall*)(Gun*, std::int32_t)>(EngineTypes::Address::Gun_SetTargetObject)(this, objectId); }
        // gun.get-full-shells-in-pool (Gun), at the running build's address: its prototype's full pool
        std::int32_t GetFullShellsInPool() { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Gun*)>(EngineTypes::Address::Gun_GetFullShellsInPool)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Gun, targetObject) == 0x2D8);
    static_assert(offsetof(Gun, damage) == 0x2DC);
    static_assert(offsetof(Gun, timeSinceShot) == 0x2E8);
    static_assert(offsetof(Gun, firing) == 0x2EC);
    static_assert(offsetof(Gun, shellPrototypeId) == 0x2F0);
    static_assert(offsetof(Gun, firingRate) == 0x2F8);
    static_assert(offsetof(Gun, firingRange) == 0x2FC);
    static_assert(offsetof(Gun, chargeSize) == 0x308);
    static_assert(offsetof(Gun, shellsInPool) == 0x314);
    static_assert(offsetof(Gun, chargeState) == 0x318);
    static_assert(offsetof(Gun, rechargingTime) == 0x31C);
    static_assert(offsetof(Gun, shellsInCharge) == 0x320);
}
