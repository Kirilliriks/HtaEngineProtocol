// SettlementHooks.h
//
// The engine's settlements (towns, lairs) spawn a truck through one routine (SpawnVehicle): a convoy
// job's caravan, a lair's vehicles. Patched to raise SettlementVehicleSpawnEvent; a listener may refuse
// the spawn. A refused spawn answers null, as the routine does with no free place, which every caller
// checks. The routine makes the truck through its prototype, so ObjectCreatingEvent never sees it.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class SettlementHooks
    {
    public:
        SettlementHooks() = delete;

        static bool Install(std::string& errorMessage);

    private:
        // Vehicle* __thiscall SpawnVehicle()
        static std::uintptr_t __fastcall SpawnVehicle(std::uintptr_t settlement, std::uintptr_t unused);

        using SpawnVehicleFunction = std::uintptr_t(__fastcall*)(std::uintptr_t settlement, std::uintptr_t unused);
        static inline SpawnVehicleFunction originalSpawnVehicle = nullptr;
    };
}
