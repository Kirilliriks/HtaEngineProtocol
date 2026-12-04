// truxx/Server/Objects/Town.h
//
// The game's Town (hta.exe: truxx\Server\Objects\Town.cpp), a Settlement.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Settlement.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct Location;
    struct Path;
    struct ResourceCoefficientNode;
    struct SceneNode;
    struct Vehicle;
    struct Workshop;

#pragma pack(push, 1)
    struct Town : Settlement
    {
        std::byte unknown141[0xEB];
        ResourceCoefficientNode* resourceCoefficients;  // 0x22C town.resource-coefficients (Town): the prices' coefficients by resource type: a std::map's head node
        std::byte unknown230[0x8];
        void** buildingsBegin;  // 0x238 town.buildings-begin (Town)
        void** buildingsEnd;  // 0x23C town.buildings-end (Town)
        std::byte unknown240[0x10];
        std::int32_t gateState;  // 0x250 town.gate-state (Town): 0 closed, 1 opening, 2 open, 3 closing (saved as GateState)
        SceneNode* gateNode;  // 0x254 town.gate-node (Town): the gate's scene node, null: no gate
        std::byte unknown258[0x58];
        float gateTime;  // 0x2B0 town.gate-time (Town): elapsed time of the gate animation (saved as GateTime)
        std::byte unknown2B4[0x18];
        float gateTimeLength;  // 0x2CC town.gate-time-length (Town): the animation's length
        std::byte unknown2D0[0x4];
        std::byte entryPath;  // 0x2D4 town.entry-path (Town): the entry path, a Path (points relative to the town; take its address)
        std::byte unknown2D5[0x1F];
        std::byte exitPath;  // 0x2F4 town.exit-path (Town): the exit path, a Path (take its address)
        std::byte unknown2F5[0x1F];
        float cameraOffset[3];  // 0x314 town.camera-offset (Town): the camera's place inside the town, from its position
        std::int32_t vehiclesOnPath;  // 0x320 town.vehicles-on-path (Town)
        std::int32_t pathTargetId;  // 0x324 town.path-target-id (Town): the id handed back for the path being driven
        std::byte unknown328[0x20];
        float timeSinceOpening;  // 0x348 town.time-since-opening (Town)
        std::int32_t savedCameraMode;  // 0x34C town.saved-camera-mode (Town)
        std::uint8_t letsPlayerIn;  // 0x350 town.lets-player-in (Town): Lua SetOpenGateToPlayer
        std::byte unknown351[0xF];
        std::uint8_t ruined;  // 0x360 town.ruined (Town): Lua SetRuined

        Town() = delete;
        Town(const Town&) = delete;
        Town& operator=(const Town&) = delete;

        static Town* At(std::uintptr_t address) { return reinterpret_cast<Town*>(address); }

        static constexpr std::int32_t HornBlockingObjectFlags = 0xA;  // town.horn-blocking-object-flags (Town): a truck whose Obj flags have any of these is not let in by its horn
        static constexpr std::int32_t EnterLocationType = 0x1;  // town.enter-location-type (Town): the child location its horn checks: <town>_enter

        // town.get-shop (Town), at the running build's address: its shop of wares, guns and gadgets; null: none
        Workshop* GetShop() { return EngineTypes::FunctionAt<Workshop*(__thiscall*)(Town*)>(EngineTypes::Address::Town_GetShop)(this); }
        // town.get-vehicle-shop (Town), at the running build's address: its first building of kind 3: cabins, baskets, trucks, chassis; null: none
        Workshop* GetVehicleShop() { return EngineTypes::FunctionAt<Workshop*(__thiscall*)(Town*)>(EngineTypes::Address::Town_GetVehicleShop)(this); }
        // town.apply-gate-state (Town), at the running build's address: the gate's animation and collision as gateState and gateTime say (needs the gate node)
        void ApplyGateState() { EngineTypes::FunctionAt<void(__thiscall*)(Town*)>(EngineTypes::Address::Town_ApplyGateState)(this); }
        // town.set-open-gate-to-player (Town), at the running build's address: letsPlayerIn
        void SetOpenGateToPlayer(bool on) { EngineTypes::FunctionAt<void(__thiscall*)(Town*, bool)>(EngineTypes::Address::Town_SetOpenGateToPlayer)(this, on); }
        // town.set-ruined (Town), at the running build's address: ruined, and the application's message 0x10405
        void SetRuined(bool on) { EngineTypes::FunctionAt<void(__thiscall*)(Town*, bool)>(EngineTypes::Address::Town_SetRuined)(this, on); }
        // town.place-vehicle-on-path (Town), at the running build's address: the vehicle at the path's start, turned along it; entering keeps the place for the town's entry cinematic
        void PlaceVehicleOnPath(Vehicle* vehicle, Path* path, bool entering) { EngineTypes::FunctionAt<void(__thiscall*)(Town*, Vehicle*, Path*, bool)>(EngineTypes::Address::Town_PlaceVehicleOnPath)(this, vehicle, path, entering); }
        // town.find-child-location (Town), at the running build's address: its child location of that type (EnterLocationType: <town>_enter); null: none. A base class's function (?)
        Location* FindChildLocation(std::int32_t type) { return EngineTypes::FunctionAt<Location*(__thiscall*)(Town*, std::int32_t)>(EngineTypes::Address::Town_FindChildLocation)(this, type); }
    };
#pragma pack(pop)

    static_assert(offsetof(Town, resourceCoefficients) == 0x22C);
    static_assert(offsetof(Town, buildingsBegin) == 0x238);
    static_assert(offsetof(Town, buildingsEnd) == 0x23C);
    static_assert(offsetof(Town, gateState) == 0x250);
    static_assert(offsetof(Town, gateNode) == 0x254);
    static_assert(offsetof(Town, gateTime) == 0x2B0);
    static_assert(offsetof(Town, gateTimeLength) == 0x2CC);
    static_assert(offsetof(Town, entryPath) == 0x2D4);
    static_assert(offsetof(Town, exitPath) == 0x2F4);
    static_assert(offsetof(Town, cameraOffset) == 0x314);
    static_assert(offsetof(Town, vehiclesOnPath) == 0x320);
    static_assert(offsetof(Town, pathTargetId) == 0x324);
    static_assert(offsetof(Town, timeSinceOpening) == 0x348);
    static_assert(offsetof(Town, savedCameraMode) == 0x34C);
    static_assert(offsetof(Town, letsPlayerIn) == 0x350);
    static_assert(offsetof(Town, ruined) == 0x360);
}
