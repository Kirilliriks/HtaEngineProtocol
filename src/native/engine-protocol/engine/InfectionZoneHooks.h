// InfectionZoneHooks.h
//
// The level's infection zones ([infection-zone]: an area that sends a gang at the player while the
// player's vehicle is inside it) and their gangs ([infection-team]: removed once the player's
// vehicle is far from all of them for a while). Both take the player's vehicle ([player]
// get-vehicle) for everything: inside or not, where and against whom the gang comes, when it goes.
// The zone's Update is patched: InfectionZoneUpdateEvent first, a listener may skip the update
// (the zone then neither follows the player nor sends a gang).
// With physics anchors (VehicleHooks::SetPhysicsAnchor: vehicles that count like the player's) each of
// them counts as the player's vehicle too: for a zone's update the player's vehicle is the one that
// triggered the zone, the first of the player's own (or its stand-in) and the anchors to come into the
// zone's polygon that is still inside (then the next one to come in), so the gang comes ahead of that one
// and goes for it, whichever player's truck it is; for a gang's think (its team think, then the removal)
// the one nearest to the gang's vehicles, so the gang goes only when every one of them is far. That
// vehicle is written to the Player for the length of the call (PlayerVehicle::Lend). Without
// anchors the zones and gangs follow the player's vehicle alone, as in the game.
// Installed when an extension listens to InfectionZoneUpdateEvent, and with the first physics anchor.

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace Engine
{
    class InfectionZoneHooks
    {
    public:
        InfectionZoneHooks() = delete;

        static bool Install(std::string& errorMessage);

    private:
        // void __thiscall InfectionZone::Update(float deltaTime, int), ret 0x8
        static void __fastcall Update(std::uintptr_t zone, std::uintptr_t unused, float deltaTime, std::int32_t argument);
        // void __thiscall InfectionTeam::Think(float deltaTime, int), ret 0x8
        static void __fastcall Think(std::uintptr_t team, std::uintptr_t unused, float deltaTime, std::int32_t argument);
        // the vehicle inside the zone that came in first (0: none); inside: the zone's vehicles now
        static std::uintptr_t TakeTriggering(std::int32_t zoneId, const std::vector<std::uintptr_t>& inside);

        using UpdateFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, float deltaTime,
                                                 std::int32_t argument);
        static inline UpdateFunction originalUpdate = nullptr;
        static inline UpdateFunction originalThink = nullptr;
        // by the zone's object id: its vehicles' object ids in the order they came in (a zone none is in has none;
        // a zone of a level gone keeps its last list, a few ids)
        static inline std::map<std::int32_t, std::vector<std::int32_t>> enteredOrder;
    };
}
