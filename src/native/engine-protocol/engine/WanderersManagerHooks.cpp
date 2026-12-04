// WanderersManagerHooks.cpp

#include "engine/WanderersManagerHooks.h"

#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"

namespace Engine
{
    bool WanderersManagerHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.spawnWanderer, &SpawnWanderer, originalSpawnWanderer,
                                    errorMessage);
    }

    void __fastcall WanderersManagerHooks::SpawnWanderer(std::uintptr_t manager, std::uintptr_t unused)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_WandererSpawn))
        {
            EngineProtocolWandererSpawnEvent event{reinterpret_cast<void*>(manager)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_WandererSpawn, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalSpawnWanderer(manager, unused);
    }
}
