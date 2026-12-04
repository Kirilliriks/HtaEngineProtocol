// InfectionZoneHooks.cpp

#include "engine/InfectionZoneHooks.h"
#include "truxx/Server/Objects/Team.h"

#include "protocol/Protocol.h"
#include "engine/PhysicObjHooks.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PlayerVehicle.h"
#include "engine/VehicleHooks.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <limits>
#include <map>
#include <vector>

namespace Engine
{
    namespace
    {
        // The vehicles that count as the player's, in the world: the player's own (or its
        // stand-in) first, then the physics anchors.
        std::vector<std::uintptr_t> GetPlayerVehicles()
        {
            std::vector<std::uintptr_t> vehicles;
            if (const int playerId = PlayerVehicle::GetId(); playerId >= 0)
            {
                const std::uintptr_t player = ObjContainerHooks::FindObject(playerId);
                if (player != 0 && EngineObject::At(player)->IsKindOf(EngineClasses::Vehicle) && VehicleHooks::IsPlaced(player))
                {
                    vehicles.push_back(player);
                }
            }
            for (const std::uintptr_t anchor : VehicleHooks::GetPhysicsAnchorVehicles())
            {
                if (std::ranges::find(vehicles, anchor) == vehicles.end())
                {
                    vehicles.push_back(anchor);
                }
            }
            return vehicles;
        }

        // The vehicles whose x and z are inside the zone's polygon, in their order.
        std::vector<std::uintptr_t> FindInside(std::uintptr_t zone, const std::vector<std::uintptr_t>& vehicles)
        {
            using ContainsFunction = bool(__fastcall*)(std::uintptr_t polygon, std::uintptr_t unused, const float* point);
            const Protocol::InfectionZones& data = Protocol::Get().infectionZones;
            const auto contains = reinterpret_cast<ContainsFunction>(data.polygonContains);
            std::vector<std::uintptr_t> inside;
            for (const std::uintptr_t vehicle : vehicles)
            {
                const Vector3 position = PhysicObjHooks::GetBodyPosition(vehicle);
                const float point[2] = {position.x, position.z};
                if (contains(zone + data.polygon, 0, point))
                {
                    inside.push_back(vehicle);
                }
            }
            return inside;
        }

        // The one of vehicles nearest to the team's vehicles; 0: the team has none in the world.
        std::uintptr_t FindNearest(std::uintptr_t team, const std::vector<std::uintptr_t>& vehicles)
        {
            const auto begin = reinterpret_cast<std::uintptr_t>(hta::Team::At(team)->vehicles);
            const auto end = reinterpret_cast<std::uintptr_t>(hta::Team::At(team)->vehiclesEnd);
            std::vector<Vector3> members;
            for (std::uintptr_t entry = begin; entry != 0 && entry < end; entry += sizeof(std::uintptr_t))
            {
                const auto member = EngineMemory::Read<std::uintptr_t>(entry);
                if (member != 0 && VehicleHooks::IsPlaced(member))
                {
                    members.push_back(PhysicObjHooks::GetBodyPosition(member));
                }
            }
            std::uintptr_t nearest = 0;
            float nearestDistance = std::numeric_limits<float>::max();
            for (const std::uintptr_t vehicle : vehicles)
            {
                const Vector3 position = PhysicObjHooks::GetBodyPosition(vehicle);
                for (const Vector3& member : members)
                {
                    if (const float distance = (member - position).Length(); distance < nearestDistance)
                    {
                        nearestDistance = distance;
                        nearest = vehicle;
                    }
                }
            }
            return nearest;
        }

        // The object id of a vehicle found in the level, for PlayerVehicle::Loan (0: -1, nothing lent).
        int LoanId(std::uintptr_t vehicle)
        {
            return vehicle != 0 ? EngineObject::At(vehicle)->GetId() : -1;
        }
    }

    bool InfectionZoneHooks::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.infectionZoneUpdate, &Update, originalUpdate, errorMessage) &&
               CodePatcher::Install(hooks.infectionTeamThink, &Think, originalThink, errorMessage);
    }

    // The zone's vehicles in the order they came in, the ones gone out dropped, the new ones after them: the first is the
    // one that triggered the zone (0: none inside).
    std::uintptr_t InfectionZoneHooks::TakeTriggering(std::int32_t zoneId, const std::vector<std::uintptr_t>& inside)
    {
        std::vector<std::int32_t>& order = enteredOrder[zoneId];
        std::erase_if(order, [&](std::int32_t objectId)
                      { return std::ranges::none_of(inside, [&](std::uintptr_t vehicle) { return EngineObject::At(vehicle)->GetId() == objectId; }); });
        for (const std::uintptr_t vehicle : inside)
        {
            if (const std::int32_t objectId = EngineObject::At(vehicle)->GetId(); std::ranges::find(order, objectId) == order.end())
            {
                order.push_back(objectId);
            }
        }
        if (order.empty())
        {
            enteredOrder.erase(zoneId);
            return 0;
        }
        const auto first = std::ranges::find_if(inside, [&](std::uintptr_t vehicle) { return EngineObject::At(vehicle)->GetId() == order.front(); });
        return first != inside.end() ? *first : 0;
    }

    void __fastcall InfectionZoneHooks::Update(std::uintptr_t zone, std::uintptr_t unused, float deltaTime, std::int32_t argument)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_InfectionZoneUpdate))
        {
            EngineProtocolInfectionZoneUpdateEvent event{EngineObject::At(zone)->GetId()};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_InfectionZoneUpdate, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        const std::vector<std::uintptr_t> inside = FindInside(zone, GetPlayerVehicles());
        const PlayerVehicle::Loan lent(LoanId(TakeTriggering(EngineObject::At(zone)->GetId(), inside)));
        originalUpdate(zone, unused, deltaTime, argument);
    }

    void __fastcall InfectionZoneHooks::Think(std::uintptr_t team, std::uintptr_t unused, float deltaTime, std::int32_t argument)
    {
        const std::vector<std::uintptr_t> vehicles = GetPlayerVehicles();
        const PlayerVehicle::Loan lent(LoanId(FindNearest(team, vehicles)));
        originalThink(team, unused, deltaTime, argument);
    }
}
