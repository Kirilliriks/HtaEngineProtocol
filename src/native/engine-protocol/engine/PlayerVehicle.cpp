// PlayerVehicle.cpp

#include "engine/PlayerVehicle.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Player.h"
#include "engine/ObjContainerHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <string>
#include <string_view>

namespace Engine
{
    namespace
    {
        constexpr std::size_t MaximumNamePrefixLength = 63;
    }

    bool PlayerVehicle::SetStandIn(int objectId)
    {
        const std::uintptr_t player = GetPlayer();
        if (objectId < 0)
        {
            if (IsStandInActive(player))
            {
                // The own vehicle may be gone meanwhile (a wreck is removed after a while; the
                // game's RemoveChild clears the id only while it is the removed one's): then none,
                // or the game could not give the player another (AddChild takes one only then).
                const bool ownExists = ownId >= 0 && ObjContainerHooks::IsVehicle(ObjContainerHooks::FindObject(ownId));
                hta::Player::At(player)->vehicleId = ownExists ? ownId : -1;
            }
            standInPlayer = 0;
            standInId = -1;
            ownId = -1;
            return true;
        }
        if (player == 0)
        {
            Log::Write("player vehicle: no player to give vehicle {}", objectId);
            return false;
        }
        if (!ObjContainerHooks::IsVehicle(ObjContainerHooks::FindObject(objectId)))
        {
            Log::Write("player vehicle: object {} is not a vehicle", objectId);
            return false;
        }
        if (std::string errorMessage;
            !CodePatcher::InstallCall(Protocol::Get().hooks.playerControlsVehicleCall, &GetControlledVehicle,
                                      originalGetVehicle, errorMessage))
        {
            Log::Write("player vehicle: the controls cannot keep the own vehicle: {}", errorMessage);
            return false;
        }
        if (std::string errorMessage; !CodePatcher::Install(Protocol::Get().hooks.passageCollect, &CollectPassage,
                                                            originalCollectPassage, errorMessage))
        {
            Log::Write("player vehicle: a pass to another map would take the stand-in: {}", errorMessage);
            return false;
        }
        if (!IsStandInActive(player))
        {
            ownId = hta::Player::At(player)->vehicleId;
        }
        standInPlayer = player;
        standInId = objectId;
        hta::Player::At(player)->vehicleId = objectId;
        return true;
    }

    bool PlayerVehicle::Lend(int objectId, int& previousId)
    {
        const std::uintptr_t player = GetPlayer();
        if (player == 0 || objectId < 0)
        {
            return false;
        }
        previousId = hta::Player::At(player)->vehicleId;
        if (previousId == objectId)
        {
            return false;
        }
        hta::Player::At(player)->vehicleId = objectId;
        return true;
    }

    void PlayerVehicle::EndLend(int objectId, int previousId)
    {
        // the call may have given the player another vehicle: that one stays
        const std::uintptr_t player = GetPlayer();
        if (player != 0 && hta::Player::At(player)->vehicleId == objectId)
        {
            hta::Player::At(player)->vehicleId = previousId;
        }
    }

    int PlayerVehicle::GetStandInId()
    {
        return IsStandInActive(GetPlayer()) ? standInId : -1;
    }

    int PlayerVehicle::GetOwnId()
    {
        const std::uintptr_t player = GetPlayer();
        if (player == 0)
        {
            return -1;
        }
        return IsStandInActive(player) ? ownId : hta::Player::At(player)->vehicleId;
    }

    int PlayerVehicle::GetId()
    {
        const std::uintptr_t player = GetPlayer();
        return player != 0 ? hta::Player::At(player)->vehicleId : -1;
    }

    std::uintptr_t PlayerVehicle::GetPlayer()
    {
        return reinterpret_cast<std::uintptr_t>(hta::Player::Instance());
    }

    // Still the Player it was written to, and the game has not given the player another vehicle.
    bool PlayerVehicle::IsStandInActive(std::uintptr_t player)
    {
        return standInId >= 0 && player != 0 && player == standInPlayer &&
               hta::Player::At(player)->vehicleId == standInId;
    }

    // The controls drive the own vehicle (nothing when it is gone: the game skips the keys then)
    // while a stand-in is the player's.
    std::uintptr_t __fastcall PlayerVehicle::GetControlledVehicle(std::uintptr_t ecx, std::uintptr_t edx)
    {
        if (!IsStandInActive(GetPlayer()))
        {
            return originalGetVehicle(ecx, edx);
        }
        const std::uintptr_t own = ownId >= 0 ? ObjContainerHooks::FindObject(ownId) : 0;
        return ObjContainerHooks::IsVehicle(own) ? own : 0;
    }

    // A pass to another map takes the Player and the vehicle at its vehicle-id. A stand-in is a vehicle of
    // this level whose parent stays behind (a team?), so the level's unload may delete it while the passage
    // still lists it, and the next level's load would register a freed object. It ends here: the own vehicle
    // passes, as without a stand-in.
    void __fastcall PlayerVehicle::CollectPassage(std::uintptr_t passage, std::uintptr_t unused)
    {
        if (IsStandInActive(GetPlayer()))
        {
            Log::Write("player vehicle: the stand-in (object {}) ends: the own vehicle ({}) passes to the next map",
                       standInId, ownId);
            SetStandIn(-1);
        }
        originalCollectPassage(passage, unused);
    }

    bool PlayerVehicle::HasPlayerVehicleName(int objectId)
    {
        const std::uintptr_t object = objectId >= 0 ? ObjContainerHooks::FindObject(objectId) : 0;
        if (object == 0)
        {
            return false;
        }
        const std::string_view prefix =
            EngineMemory::ReadText(Protocol::Get().player.vehicleNamePrefix, MaximumNamePrefixLength);
        return !prefix.empty() && EngineObject::At(object)->GetName().starts_with(prefix);
    }

    bool PlayerVehicle::IsPlayerVehicleCopy(int objectId)
    {
        const std::uintptr_t object = objectId >= 0 ? ObjContainerHooks::FindObject(objectId) : 0;
        if (!ObjContainerHooks::IsVehicle(object))
        {
            return false;
        }
        const std::string name(EngineObject::At(object)->GetName());
        // the workshop copies the truck the game takes as the player's (get-vehicle: a stand-in
        // while one is active), and the own one stays the player's truck behind it
        for (const int playerTruckId : {GetOwnId(), GetId()})
        {
            if (playerTruckId == objectId)
            {
                return false;
            }
            const std::uintptr_t playerTruck = playerTruckId >= 0 ? ObjContainerHooks::FindObject(playerTruckId) : 0;
            if (ObjContainerHooks::IsVehicle(playerTruck) && !name.empty() && EngineObject::At(playerTruck)->GetName() == name)
            {
                return true;
            }
        }
        return false;
    }
}
