// RelationshipHooks.h
//
// The relationship manager ("truxx\Server\Relationship.cpp"): what every side (belong) thinks of
// every other, as a tolerance per pair from 0 to 3 (data\gamedata\relationship.xml at a level's
// start, the saved game's after a load). Lua SetTolerance / IncTolerance and the engine's own calls
// change a pair; the player's vehicle hurting another side's object lowers that side's tolerance
// toward the player's side (PlayerHurtObject, only for a player-controlled vehicle).
//
// Patched for the events: the tolerance writers raise ToleranceChangeEvent before (a listener may
// block it) and after, the load after (kind Loaded). SetTolerance writes a pair without the event.
// SetAngersSides lets another vehicle's hits change the tolerances like the player's vehicle's.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class RelationshipHooks
    {
    public:
        RelationshipHooks() = delete;

        static bool InstallChanges(std::string& errorMessage);

        // The sides' range; false without a relationship manager (no level).
        static bool GetSideRange(std::int32_t& minimum, std::int32_t& maximum);

        // The pair's tolerance (4 for the same side); false without a relationship manager or for
        // a side outside the range.
        static bool GetTolerance(std::int32_t belong1, std::int32_t belong2, float& tolerance);

        // Writes the pair's tolerance as Lua SetTolerance does, without the event; false without a
        // relationship manager, for the same side or a side outside the range.
        static bool SetTolerance(std::int32_t belong1, std::int32_t belong2, float tolerance);

        // The hits of the vehicle with this object id change the tolerances like the player's
        // vehicle's (angers), or stop; it ends with the vehicle. False (logged) when it is not
        // a vehicle or the checks could not be patched.
        static bool SetAngersSides(int objectId, bool angers);
        // The object leaves the object table (ObjectContainer's removal patch), so its id may name
        // another one later; ForgetAll: the table is reset (a level's unload). Game thread.
        static void Forget(std::uintptr_t object);
        static void ForgetAll() { angryVehicles.clear(); }

    private:
        // void __thiscall SetTolerance / IncTolerance(int belong1, int belong2, float), ret 0xC
        using ToleranceFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, std::int32_t belong1,
                                                    std::int32_t belong2, float value);
        // __thiscall Load(xml node, argument), ret 0x8 (its result passed on as it is)
        using LoadFunction = std::uint32_t(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t node,
                                                        std::uintptr_t argument);
        // bool __thiscall (Vehicle*)::IsPlayerControlled()
        using PlayerControlledFunction = bool(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused);

        template <EngineProtocolToleranceChangeKind Kind>
        static void __fastcall ToleranceHook(std::uintptr_t manager, std::uintptr_t unused, std::int32_t belong1,
                                             std::int32_t belong2, float value);
        static std::uint32_t __fastcall LoadHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t node,
                                                 std::uintptr_t argument);
        static bool __fastcall ChassisHurtCheckHook(std::uintptr_t vehicle, std::uintptr_t unused);
        static bool __fastcall ObjectHurtCheckHook(std::uintptr_t vehicle, std::uintptr_t unused);

        static std::uintptr_t GetManager();
        // Both sides in the manager's range and not the same (a pair the writers change).
        static bool IsPair(std::uintptr_t manager, std::int32_t belong1, std::int32_t belong2);
        static float ReadTolerance(std::uintptr_t manager, std::int32_t belong1, std::int32_t belong2);
        static bool AngersSides(std::uintptr_t vehicle);

        static inline ToleranceFunction originalSetTolerance = nullptr;
        static inline ToleranceFunction originalIncTolerance = nullptr;
        static inline LoadFunction originalLoad = nullptr;
        static inline PlayerControlledFunction originalChassisHurtCheck = nullptr;
        static inline PlayerControlledFunction originalObjectHurtCheck = nullptr;
        static inline std::vector<int> angryVehicles;  // object ids, each until its vehicle leaves the table (game thread)
    };
}
