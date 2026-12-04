// CaravanTeamHooks.cpp

#include "engine/CaravanTeamHooks.h"

#include "engine/ObjContainerHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/CaravanTeam.h"

namespace Engine
{
    bool CaravanTeamHooks::SetMoveOutWatchers(const std::int32_t* objectIds, std::int32_t count)
    {
        const Protocol& data = Protocol::Get();
        if (std::string errorMessage;
            count > 0 && (data.caravanTeam.moveOutDistance == 0 ||
                          !CodePatcher::Install(data.hooks.caravanTeamUpdate, &UpdateHook, originalUpdate, errorMessage)))
        {
            Log::Write("caravan teams: the other trucks cannot keep them from leaving ({})", errorMessage);
            return false;
        }
        watchers.assign(objectIds, objectIds + (objectIds != nullptr && count > 0 ? count : 0));
        return true;
    }

    // The game's update removes a waiting team's vehicles once the player's truck is far: while a watched
    // vehicle is as near as the game's move-out distance, this update runs as if the team did not wait yet.
    void __fastcall CaravanTeamHooks::UpdateHook(std::uintptr_t team, std::uintptr_t unused, std::uintptr_t first,
                                             std::uintptr_t second)
    {
        const auto waiting = reinterpret_cast<std::uintptr_t>(&hta::CaravanTeam::At(team)->waitingForPlayerToMoveOut);
        if (watchers.empty() || EngineMemory::Read<std::uint8_t>(waiting) == 0 || !IsWatcherNear(team))
        {
            originalUpdate(team, unused, first, second);
            return;
        }
        EngineMemory::Write<std::uint8_t>(waiting, 0);
        originalUpdate(team, unused, first, second);
        EngineMemory::Write<std::uint8_t>(waiting, 1);
    }

    bool CaravanTeamHooks::IsWatcherNear(std::uintptr_t team)
    {
        const Protocol::CaravanTeam& data = Protocol::Get().caravanTeam;
        const float distance = EngineMemory::Read<float>(data.moveOutDistance);
        for (const std::int32_t objectId : watchers)
        {
            const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
            if (vehicle != 0 && EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) &&
                hta::CaravanTeam::At(team)->DistanceTo(hta::Vehicle::At(vehicle)) <= distance)
            {
                return true;
            }
        }
        return false;
    }
}
