// ServerHooks.h
//
// The game's server (hta.exe "Server\server.cpp"): the level's world. It is created once when the
// game starts; every level - the main menu's scene too - is set up in it (Server::Init), loaded,
// and unloaded again. Server::Init is patched:
//  - LevelLoadedEvent when the server was set up for a level: data\scripts\server.lua ran, the
//    old level's objects are gone, the new level's map and objects are loaded next.
// Server::UpdatePhysics ([hooks] server-physics-step) is patched too: its first call after Init, which a level's load
// makes right after the level's objects, settles the level's pieces first (ParticleSplinters::Settle).
// The level's frame (Server::Update) raises LevelTickEvent through ObjectContainer::Update.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace Engine
{
    class ServerHooks
    {
    public:
        ServerHooks() = delete;

        static bool Install(std::string& errorMessage);
        // Patches the physics step (the pieces settled at a level's load).
        static bool InstallPhysicsStep(std::string& errorMessage);

        // The name of the level being played; empty when there is none.
        static std::string_view GetLevelName();

    private:
        // void __thiscall Init(game), ret 0x4
        static void __fastcall Init(std::uintptr_t server, std::uintptr_t unused, std::uintptr_t game);

        using InitFunction = void(__fastcall*)(std::uintptr_t server, std::uintptr_t unused, std::uintptr_t game);
        static inline InitFunction originalInit = nullptr;
        // void __thiscall UpdatePhysics(float step), ret 0x4 (? this unused)
        static void __fastcall PhysicsStep(std::uintptr_t server, std::uintptr_t unused, float step);
        using PhysicsStepFunction = void(__fastcall*)(std::uintptr_t server, std::uintptr_t unused, float step);
        static inline PhysicsStepFunction originalPhysicsStep = nullptr;
        static inline bool levelLoading = false;  // from Init to the physics' first step after it

        static inline std::uint32_t levelNumber = 0;
    };
}
