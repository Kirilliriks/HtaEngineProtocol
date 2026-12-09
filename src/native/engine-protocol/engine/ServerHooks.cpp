// ServerHooks.cpp

#include "engine/ServerHooks.h"
#include "truxx/Server/Level.h"
#include "truxx/Server/server.h"

#include "engine/ParticleSplinters.h"
#include "engine/ScriptThreads.h"
#include "engine/debug/AddressSpaceLog.h"
#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

#include <format>
#include <string>

namespace Engine
{
    bool ServerHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.serverInit, &Init, originalInit, errorMessage);
    }

    std::string_view ServerHooks::GetLevelName()
    {
        const hta::Server* const server = hta::Server::Instance();
        const hta::Level* const level = server != nullptr ? server->level : nullptr;
        const char* const name = level != nullptr ? level->name : nullptr;
        return name != nullptr ? std::string_view(name) : std::string_view();
    }

    // Runs inside the engine, while a level is being loaded (the main thread).
    bool ServerHooks::InstallPhysicsStep(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.serverPhysicsStep, &PhysicsStep, originalPhysicsStep,
                                    errorMessage);
    }

    void __fastcall ServerHooks::PhysicsStep(std::uintptr_t server, std::uintptr_t unused, float step)
    {
        if (levelLoading)
        {
            levelLoading = false;
            ParticleSplinters::Settle();
        }
        originalPhysicsStep(server, unused, step);
    }

    void __fastcall ServerHooks::Init(std::uintptr_t server, std::uintptr_t unused, std::uintptr_t game)
    {
        // the load makes the level's objects, then steps the physics: its first step settles the pieces first
        levelLoading = true;
        originalInit(server, unused, game);
        ScriptThreads::DropAll();  // their triggers were the level's before
        const std::string levelName(GetLevelName());
        AddressSpaceLog::Write(std::format("level '{}'", levelName));
        EngineProtocolLevelLoadedEvent event{levelNumber++, levelName.c_str()};
        EventDispatcher::Dispatch(EngineProtocolEvent_LevelLoaded, &event);
    }
}
