// WanderersManagerHooks.h
//
// The engine's caravan manager: it spawns caravans and vagabond teams on its own
// (SpawnRandomWanderer). Patched to raise WandererSpawnEvent; a listener may skip the spawn.
// (The engine's own callers do not check whether a vehicle was created, so a spawn is stopped
// where it starts, not inside CreateNewObject.)

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class WanderersManagerHooks
    {
    public:
        WanderersManagerHooks() = delete;

        static bool Install(std::string& errorMessage);

    private:
        // void __thiscall SpawnRandomWanderer()
        static void __fastcall SpawnWanderer(std::uintptr_t manager, std::uintptr_t unused);

        using SpawnWandererFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused);
        static inline SpawnWandererFunction originalSpawnWanderer = nullptr;
    };
}
