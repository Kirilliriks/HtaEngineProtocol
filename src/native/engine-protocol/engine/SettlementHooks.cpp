// SettlementHooks.cpp

#include "engine/SettlementHooks.h"

#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"

namespace Engine
{
    bool SettlementHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.settlementSpawnVehicle, &SpawnVehicle, originalSpawnVehicle,
                                    errorMessage);
    }

    std::uintptr_t __fastcall SettlementHooks::SpawnVehicle(std::uintptr_t settlement, std::uintptr_t unused)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_SettlementVehicleSpawn))
        {
            EngineProtocolSettlementVehicleSpawnEvent event{reinterpret_cast<void*>(settlement)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_SettlementVehicleSpawn, &event) ==
                EngineProtocolEventResult_Block)
            {
                return 0;
            }
        }
        return originalSpawnVehicle(settlement, unused);
    }
}
