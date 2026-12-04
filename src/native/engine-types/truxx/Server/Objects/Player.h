// truxx/Server/Objects/Player.h
//
// The game's Player (hta.exe: truxx\Server\Objects\Player.cpp), a Obj.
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
    struct Vehicle;

#pragma pack(push, 1)
    struct Player : Obj
    {
        std::byte unknown78[0xA0];
        std::int32_t money;  // 0x118 player.money (Player): never below 0
        std::byte unknown11C[0x1C];
        std::int32_t vehicleId;  // 0x138 player.vehicle-id (Player): its truck's object id, -1: none; what every "player's truck" reads (EngineProtocol's stand-in writes another's here)
        std::byte unknown13C[0x14];
        std::int32_t target;  // 0x150 player.target (Player): the object id of its target, -1: none

        Player() = delete;
        Player(const Player&) = delete;
        Player& operator=(const Player&) = delete;

        static Player* At(std::uintptr_t address) { return reinterpret_cast<Player*>(address); }

        // player.get-vehicle (Player), at the running build's address: the vehicle of vehicleId; null without one, or dead, removed or in a repository
        Vehicle* GetVehicle() { return EngineTypes::FunctionAt<Vehicle*(__thiscall*)(Player*)>(EngineTypes::Address::Player_GetVehicle)(this); }
        // player.player-variable, the global at the running build's address: g_Player (null without a level)
        static Player*& Instance() { return EngineTypes::GlobalAt<Player*>(EngineTypes::Address::Player_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(Player, money) == 0x118);
    static_assert(offsetof(Player, vehicleId) == 0x138);
    static_assert(offsetof(Player, target) == 0x150);
}
