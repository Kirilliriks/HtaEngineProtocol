// truxx/Server/server.h
//
// The game's Server (hta.exe: truxx\Server\server.cpp).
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
    struct Level;

#pragma pack(push, 1)
    struct Server
    {
        std::byte unknown0[0x8];
        std::uint8_t running;  // 0x8 server.running (Server): set by its load: its update does nothing until then
        std::byte unknown9[0x3];
        void* world;  // 0xC server.world (Server): the world (the weather manager lies in it)
        Level* level;  // 0x10 server.level (Server): the level being played; null after its unload
        std::byte unknown14[0x29];
        std::uint8_t paused;  // 0x3D server.paused (Server): while set its update passes no time (F8)

        Server() = delete;
        Server(const Server&) = delete;
        Server& operator=(const Server&) = delete;

        static Server* At(std::uintptr_t address) { return reinterpret_cast<Server*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // server.variable, the global at the running build's address: the game's server, made once when the game starts
        static Server*& Instance() { return EngineTypes::GlobalAt<Server*>(EngineTypes::Address::Server_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(Server, running) == 0x8);
    static_assert(offsetof(Server, world) == 0xC);
    static_assert(offsetof(Server, level) == 0x10);
    static_assert(offsetof(Server, paused) == 0x3D);
}
