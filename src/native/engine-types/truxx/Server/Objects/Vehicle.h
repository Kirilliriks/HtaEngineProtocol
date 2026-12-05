// truxx/Server/Objects/Vehicle.h
//
// The game's Vehicle (hta.exe: truxx\Server\Objects\Vehicle.cpp), a ComplexPhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct Cabin;
    struct FuelBlock;
    struct Gadget;
    struct GadgetNode;
    struct Path;
    struct VehiclePart;

#pragma pack(push, 1)
    struct Vehicle : ComplexPhysicObj
    {
        std::byte unknown135[0x1B];
        std::byte* wheelsBegin;  // 0x150 vehicle.wheels-begin (Vehicle): its first wheel entry (WheelEntrySize bytes each)
        std::byte* wheelsEnd;  // 0x154 vehicle.wheels-end (Vehicle)
        std::byte unknown158[0x64];
        std::uint8_t horn;  // 0x1BC vehicle.horn (Vehicle)
        std::uint8_t godMode;  // 0x1BD vehicle.god-mode (Vehicle)
        std::uint8_t immortalMode;  // 0x1BE vehicle.immortal-mode (Vehicle)
        std::byte unknown1BF[0x15];
        float timeAfterDeath;  // 0x1D4 vehicle.time-after-death (Vehicle)
        std::byte unknown1D8[0x18];
        GadgetNode* gadgetsHead;  // 0x1F0 vehicle.gadgets-head (Vehicle): its cabin's gadgets, std::map<int slot, Gadget*>: its head node
        std::byte unknown1F4[0x24];
        std::uint8_t maxSpeedLimited;  // 0x218 vehicle.max-speed-limited (Vehicle): maxSpeedLimit applies
        std::byte unknown219[0x3];
        float maxSpeedLimit;  // 0x21C vehicle.max-speed-limit (Vehicle): m/s
        std::byte unknown220[0xC];
        float throttle;  // 0x22C vehicle.throttle (Vehicle)
        float brake;  // 0x230 vehicle.brake (Vehicle)
        float effectiveThrottle;  // 0x234 vehicle.effective-throttle (Vehicle)
        float driveDirection;  // 0x238 vehicle.drive-direction (Vehicle)
        std::byte unknown23C[0xC];
        std::uint8_t scriptThrottle;  // 0x248 vehicle.script-throttle (Vehicle)
        std::uint8_t parkingBrake;  // 0x249 vehicle.parking-brake (Vehicle)
        std::byte unknown24A[0x16];
        float steer;  // 0x260 vehicle.steer (Vehicle)
        std::byte unknown264[0x4];
        std::int32_t cursorTarget;  // 0x268 vehicle.cursor-target (Vehicle): object id under the player's cursor
        float aimPoint[3];  // 0x26C vehicle.aim-point (Vehicle): the point its guns aim at
        std::byte unknown278[0x64];
        std::uint8_t playerControlled;  // 0x2DC vehicle.player-controlled (Vehicle)
        std::byte unknown2DD[0x23];
        void* route;  // 0x300 vehicle.route (Vehicle)
        std::byte unknown304[0x5];
        std::uint8_t customControl;  // 0x309 vehicle.custom-control (Vehicle)
        std::byte unknown30A[0x2A];
        std::int32_t moveStatus;  // 0x334 vehicle.move-status (Vehicle): 0 standing, 1 follow route, 2 drive to point
        std::byte unknown338[0x4];
        std::int32_t deathKind;  // 0x33C vehicle.death-kind (Vehicle)
        void* killingHitPart;  // 0x340 vehicle.killing-hit-part (Vehicle): null: Die singles out no part
        std::byte unknown344[0x8];
        void* cargoRepository;  // 0x34C vehicle.cargo-repository (Vehicle)
        void* groundRepository;  // 0x350 vehicle.ground-repository (Vehicle)
        std::byte unknown354[0x4];
        std::int32_t* lightsState;  // 0x358 vehicle.lights-state (Vehicle): [LightsStateHeadlights / 4]: HeadlightsOn or HeadlightsOff
        std::byte unknown35C[0x58];
        std::int32_t towedVehicleId;  // 0x3B4 vehicle.towed-vehicle-id (Vehicle)

        Vehicle() = delete;
        Vehicle(const Vehicle&) = delete;
        Vehicle& operator=(const Vehicle&) = delete;

        static Vehicle* At(std::uintptr_t address) { return reinterpret_cast<Vehicle*>(address); }

        static constexpr std::uint32_t LightsStateHeadlights = 0x4;  // vehicle.lights-state-headlights (Vehicle): byte offset of the headlights' value in lightsState
        static constexpr std::int32_t HeadlightsOn = 0xD;  // vehicle.headlights-on (Vehicle)
        static constexpr std::int32_t HeadlightsOff = 0xC;  // vehicle.headlights-off (Vehicle)
        static constexpr std::uint32_t WheelEntrySize = 0x24;  // vehicle.wheel-entry-size (Vehicle)
        static constexpr std::uint32_t WheelEntryObject = 0x20;  // vehicle.wheel-entry-object (Vehicle): in a wheel entry: the wheel (a PhysicObj*)

        // function table +0x110, vehicle.get-mass-function (Vehicle)
        float GetMass() { return EngineTypes::Virtual<float(__thiscall*)(Vehicle*)>(this, 0x110)(this); }
        // function table +0x180, vehicle.set-physics-enabled (Vehicle)
        void SetPhysicsEnabled(bool on) { EngineTypes::Virtual<void(__thiscall*)(Vehicle*, bool)>(this, 0x180)(this, on); }
        // function table +0xC8, vehicle.show-function (Vehicle): Lua SetVisible
        void Show() { EngineTypes::Virtual<void(__thiscall*)(Vehicle*)>(this, 0xC8)(this); }
        // function table +0xCC, vehicle.hide-function (Vehicle): Lua SetInvisible
        void Hide() { EngineTypes::Virtual<void(__thiscall*)(Vehicle*)>(this, 0xCC)(this); }
        // function table +0x11C, local-map.vehicle-direction-function (Vehicle): its heading (a Vector3, in temp or its own)
        const float* GetDirection(float* temp) { return EngineTypes::Virtual<const float*(__thiscall*)(Vehicle*, float*)>(this, 0x11C)(this, temp); }
        // function table +0xCC, workshop.vehicle-to-sell-init-function (Vehicle): what the trade window's try-on truck runs right after it is made (the vehicle runs it on its wheels too)
        void InitVehicleToSell() { EngineTypes::Virtual<void(__thiscall*)(Vehicle*)>(this, 0xCC)(this); }

        // vehicle.get-cabin (Vehicle), at the running build's address: null: none
        Cabin* GetCabin() { return EngineTypes::FunctionAt<Cabin*(__thiscall*)(Vehicle*)>(EngineTypes::Address::Vehicle_GetCabin)(this); }
        // chassis.get-fuel-block (Vehicle), at the running build's address: the chassis' fuel value block, null: no chassis
        FuelBlock* GetChassisFuel() { return EngineTypes::FunctionAt<FuelBlock*(__thiscall*)(Vehicle*)>(EngineTypes::Address::Vehicle_GetChassisFuel)(this); }
        // vehicle.get-top-speed (Vehicle), at the running build's address: m/s; reads a player-controlled vehicle's chassis unchecked
        float GetTopSpeed() { return EngineTypes::FunctionAt<float(__thiscall*)(Vehicle*)>(EngineTypes::Address::Vehicle_GetTopSpeed)(this); }
        // vehicle.get-unstuck (Vehicle), at the running build's address: the game's get-unstuck; needs a body
        void GetOutOfDifficultPlace() { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*)>(EngineTypes::Address::Vehicle_GetOutOfDifficultPlace)(this); }
        // vehicle.set-town-path-flag (Vehicle), at the running build's address
        void SetTownPathFlag(bool on) { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*, bool)>(EngineTypes::Address::Vehicle_SetTownPathFlag)(this, on); }
        // workshop.set-cabin (Vehicle), at the running build's address
        void SetCabin(VehiclePart* part) { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*, VehiclePart*)>(EngineTypes::Address::Vehicle_SetCabin)(this, part); }
        // workshop.set-basket (Vehicle), at the running build's address
        void SetBasket(VehiclePart* part) { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*, VehiclePart*)>(EngineTypes::Address::Vehicle_SetBasket)(this, part); }
        // workshop.vehicle-map-skin (Vehicle), at the running build's address: the skin SetSkin takes for a workshop's skin index (the chassis' own skins when it has them)
        std::int32_t MapSkin(std::int32_t skinIndex) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Vehicle*, std::int32_t)>(EngineTypes::Address::Vehicle_MapSkin)(this, skinIndex); }
        // vehicle.follow-path (Vehicle), at the running build's address: drives it along the path; the id a town keeps in pathTargetId
        std::int32_t FollowPath(Path* path) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Vehicle*, Path*)>(EngineTypes::Address::Vehicle_FollowPath)(this, path); }
        // workshop.set-position-on-ground (Vehicle), at the running build's address: Lua obj:SetGamePositionOnGround(position) passes (position, true, 0)
        void SetGamePositionOnGround(const float* position, bool second, std::int32_t third) { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*, const float*, bool, std::int32_t)>(EngineTypes::Address::Vehicle_SetGamePositionOnGround)(this, position, second, third); }
        // workshop.vehicle-placed-message (Vehicle), at the running build's address: (our name) sends message 0x2605 with the argument to its components; the truck deal: 0 once the truck is placed
        void NotifyPlaced(std::int32_t argument) { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*, std::int32_t)>(EngineTypes::Address::Vehicle_NotifyPlaced)(this, argument); }
        // vehicle.fill-ground (Vehicle), at the running build's address: its ground repository filled from the chests around it
        void FillGround() { EngineTypes::FunctionAt<void(__thiscall*)(Vehicle*)>(EngineTypes::Address::Vehicle_FillGround)(this); }
        // vehicle.add-gadget (Vehicle), at the running build's address: into the slot its slot field names (-1: the first free one that takes it) with the gadget's change of the vehicle; false: no such slot
        bool AddGadget(Gadget* gadget) { return EngineTypes::FunctionAt<bool(__thiscall*)(Vehicle*, Gadget*)>(EngineTypes::Address::Vehicle_AddGadget)(this, gadget); }
        // vehicle.take-from-ground (Vehicle), at the running build's address: the ground's items into its trunk; taken: a std::vector<int> of the object ids taken
        std::uint8_t TakeFromGround(std::uint32_t fromChests, std::int32_t* count, void* taken) { return EngineTypes::FunctionAt<std::uint8_t(__thiscall*)(Vehicle*, std::uint32_t, std::int32_t*, void*)>(EngineTypes::Address::Vehicle_TakeFromGround)(this, fromChests, count, taken); }
        // vehicle.lock-timeout-variable, the global at the running build's address: how long a rocket lock holds (globalproperties.xml LockTimeout)
        static float& LockTimeout() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::Vehicle_LockTimeout); }
        // vehicle.physics-turn-on-distance-variable, the global at the running build's address: nearer the player's truck a vehicle's physics runs
        static float& PhysicsTurnOnDistance() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::Vehicle_PhysicsTurnOnDistance); }
        // vehicle.physics-turn-off-distance-variable, the global at the running build's address: farther it stops
        static float& PhysicsTurnOffDistance() { return EngineTypes::GlobalAt<float>(EngineTypes::Address::Vehicle_PhysicsTurnOffDistance); }
    };
#pragma pack(pop)

    static_assert(offsetof(Vehicle, wheelsBegin) == 0x150);
    static_assert(offsetof(Vehicle, wheelsEnd) == 0x154);
    static_assert(offsetof(Vehicle, horn) == 0x1BC);
    static_assert(offsetof(Vehicle, godMode) == 0x1BD);
    static_assert(offsetof(Vehicle, immortalMode) == 0x1BE);
    static_assert(offsetof(Vehicle, timeAfterDeath) == 0x1D4);
    static_assert(offsetof(Vehicle, gadgetsHead) == 0x1F0);
    static_assert(offsetof(Vehicle, maxSpeedLimited) == 0x218);
    static_assert(offsetof(Vehicle, maxSpeedLimit) == 0x21C);
    static_assert(offsetof(Vehicle, throttle) == 0x22C);
    static_assert(offsetof(Vehicle, brake) == 0x230);
    static_assert(offsetof(Vehicle, effectiveThrottle) == 0x234);
    static_assert(offsetof(Vehicle, driveDirection) == 0x238);
    static_assert(offsetof(Vehicle, scriptThrottle) == 0x248);
    static_assert(offsetof(Vehicle, parkingBrake) == 0x249);
    static_assert(offsetof(Vehicle, steer) == 0x260);
    static_assert(offsetof(Vehicle, cursorTarget) == 0x268);
    static_assert(offsetof(Vehicle, aimPoint) == 0x26C);
    static_assert(offsetof(Vehicle, playerControlled) == 0x2DC);
    static_assert(offsetof(Vehicle, route) == 0x300);
    static_assert(offsetof(Vehicle, customControl) == 0x309);
    static_assert(offsetof(Vehicle, moveStatus) == 0x334);
    static_assert(offsetof(Vehicle, deathKind) == 0x33C);
    static_assert(offsetof(Vehicle, killingHitPart) == 0x340);
    static_assert(offsetof(Vehicle, cargoRepository) == 0x34C);
    static_assert(offsetof(Vehicle, groundRepository) == 0x350);
    static_assert(offsetof(Vehicle, lightsState) == 0x358);
    static_assert(offsetof(Vehicle, towedVehicleId) == 0x3B4);
}
