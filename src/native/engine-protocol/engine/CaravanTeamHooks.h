// CaravanTeamHooks.h
//
// The caravans' and vagabonds' teams ([caravan-team], class CaravanTeam): one whose way is done waits for the
// player to move out and then removes all its vehicles, once the player's truck ([player] get-vehicle) is
// farther than the game's move-out distance. SetMoveOutWatchers adds vehicles that count as the player's for it
// (other players' trucks): while one of them is near, the team's update ([hooks] caravan-team-update) removes
// nothing, and it waits on. Game thread.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class CaravanTeamHooks
    {
    public:
        CaravanTeamHooks() = delete;

        // The watched vehicles (object ids; none: the game's own rule). False (logged) when the update cannot
        // be patched.
        static bool SetMoveOutWatchers(const std::int32_t* objectIds, std::int32_t count);

    private:
        // void __thiscall CaravanTeam::Update(int, int), ret 0x8
        static void __fastcall UpdateHook(std::uintptr_t team, std::uintptr_t unused, std::uintptr_t first,
                                          std::uintptr_t second);
        static bool IsWatcherNear(std::uintptr_t team);

        using UpdateFunction = void(__fastcall*)(std::uintptr_t team, std::uintptr_t unused, std::uintptr_t first,
                                                 std::uintptr_t second);
        static inline UpdateFunction originalUpdate = nullptr;
        static inline std::vector<std::int32_t> watchers;  // game thread
    };
}
