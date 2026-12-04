// DynamicQuestHooks.h
//
// The towns' jobs: dynamic quests ("truxx\Server\DynamicQuestManager.cpp", "Server\Objects\
// DynamicQuest*.cpp"), objects of the object table of the classes DynamicQuestHunt, Peace, Convoy,
// Reach and Destroy. A town makes one now and then (CreateDynamicQuest), its npc's dialog offers
// the ones that are not taken, and every status change - taken, done (it pays the player), failed,
// removed - goes through DynamicQuest::SetStatus. A hunt's end pays more in its own Finish.
//
// Patched for the events: SetStatus raises DynamicQuestStatusEvent, CreateDynamicQuest
// DynamicQuestCreateEvent (it takes the type in ecx and the target in edx: a
// CodePatcher::RegisterConvention), the hunt's Finish DynamicQuestFinishEvent; a listener may block
// each before.
//
// The jobs count the player's own vehicle: a reach job is done when it enters the target, a hunt
// counts its kills, a convoy fails when it is too far from the escorted vehicle. SetVehicles names
// other vehicles that count instead for one job (a co-op caravan's trucks): the calls that ask for
// the player's vehicle there (CodePatcher::InstallCall) then look at them.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace Engine
{
    class DynamicQuestHooks
    {
    public:
        DynamicQuestHooks() = delete;

        // Patches SetStatus, CreateDynamicQuest and the hunt's Finish (the three events).
        static bool Install(std::string& errorMessage);

        // The jobs of the object table, up to capacity into quests; how many there are.
        static int GetAll(EngineProtocolDynamicQuest* quests, int capacity);
        // The job with this object id into quest; false when it is none.
        static bool Get(int questId, EngineProtocolDynamicQuest& quest);

        // As the game makes one (the events included); its id, -1 for none.
        static int Create(int type, int targetId, int hirerId, int reward);
        // As the game changes it (the events included); true when it has that status now.
        static bool SetStatus(int questId, std::int32_t status);

        // The vehicles that count as the player's for this job (none: the player's own again).
        static bool SetVehicles(int questId, const std::int32_t* vehicleIds, int count);
        // True: another game decides this job: its kind's update and messages do nothing here (a hunt's clock
        // runs on, for its window; its end is DynamicQuestFinishEvent's), and done it shows no money line
        // (that game pays); disabled false gives it both back. False: no such job, or a patch failed (logged).
        static bool SetLogicDisabled(int questId, bool disabled);
        // As the hirer's turning enemy fails a taken job: its failure message, status failed. True when it is.
        static bool Fail(int questId);
        // True: the team this taken convoy made stays while it has no vehicle; false: the game's rule again.
        // False returned: no convoy, or no team of its own yet or any more.
        static bool SetConvoyTeamKept(int questId, bool kept);

        // A hunt's seconds since it was taken; false when the job is none or no hunt.
        static bool GetHuntTime(int questId, float& seconds);
        static bool SetHuntTime(int questId, float seconds);

        // The object table is reset (ObjContainerHooks::ResetSlots, a level's unload): its jobs are gone and
        // their ids are given out again, so nothing kept by a job's id stays.
        static void ForgetAll();

    private:
        // void __thiscall DynamicQuest::SetStatus(int status), ret 0x4
        using SetStatusFunction = void(__fastcall*)(std::uintptr_t quest, std::uintptr_t unused, std::int32_t status);
        // DynamicQuest* CreateDynamicQuest(int type in ecx, int targetId in edx, int hirerId), ret 0x4:
        // as __stdcall(type, targetId, hirerId)
        using CreateFunction = std::uintptr_t(__stdcall*)(std::int32_t type, std::int32_t targetId, std::int32_t hirerId);
        // void __thiscall DynamicQuestHunt::Finish()
        using FinishFunction = void(__fastcall*)(std::uintptr_t quest, std::uintptr_t unused);
        // Vehicle* __thiscall Player::GetVehicle() at the reach's call (esi the quest, edi the
        // object that entered): as __stdcall(player, quest, entered)
        using ReachVehicleFunction = std::uintptr_t(__stdcall*)(std::uintptr_t player, std::uintptr_t quest,
                                                                 std::uintptr_t entered);
        // int __thiscall Obj::GetLastDamageSource() at the vehicle death's call (edi the player's
        // vehicle id): as __stdcall(victim, playerVehicleId)
        using KillSourceFunction = std::int32_t(__stdcall*)(std::uintptr_t victim, std::int32_t playerVehicleId);
        // void __thiscall DynamicQuestHunt::CountKill(int belong), ret 0x4
        using CountKillFunction = void(__fastcall*)(std::uintptr_t quest, std::uintptr_t unused, std::int32_t belong);
        // Vehicle* GetPlayerVehicle() at the convoy's call (esi the quest, edi the escorted
        // object): as __stdcall(ecx, quest, escorted)
        using ConvoyVehicleFunction = std::uintptr_t(__stdcall*)(std::uintptr_t ecx, std::uintptr_t quest,
                                                                  std::uintptr_t escorted);

        static void __fastcall SetStatusHook(std::uintptr_t quest, std::uintptr_t unused, std::int32_t status);
        static std::uintptr_t __stdcall CreateHook(std::int32_t type, std::int32_t targetId, std::int32_t hirerId);
        static void __fastcall FinishHook(std::uintptr_t quest, std::uintptr_t unused);
        static std::uintptr_t __stdcall ReachVehicleHook(std::uintptr_t player, std::uintptr_t quest,
                                                         std::uintptr_t entered);
        static std::int32_t __stdcall KillSourceHook(std::uintptr_t victim, std::int32_t playerVehicleId);
        static void __fastcall CountKillHook(std::uintptr_t quest, std::uintptr_t unused, std::int32_t belong);
        static std::uintptr_t __stdcall ConvoyVehicleHook(std::uintptr_t ecx, std::uintptr_t quest,
                                                          std::uintptr_t escorted);
        // the distance the convoy's update allows (its prototype's); unknown: no limit
        static float GetConvoyMaxDistance(std::uintptr_t quest);

        static bool InstallVehicles(std::string& errorMessage);
        static bool InstallLogicDisabling(std::string& errorMessage);
        static bool IsLogicDisabled(std::uintptr_t quest);
        // void __thiscall (kind)::Update(float deltaTime, int), ret 0x8
        using UpdateFunction = void(__fastcall*)(std::uintptr_t quest, std::uintptr_t unused, float deltaTime, std::int32_t flag);
        // int __thiscall (kind)::OnMessage(const Message* message), ret 0x4
        using MessageFunction = std::int32_t(__fastcall*)(std::uintptr_t quest, std::uintptr_t unused, std::uintptr_t message);
        template <int Kind>
        static void __fastcall UpdateHook(std::uintptr_t quest, std::uintptr_t unused, float deltaTime, std::int32_t flag);
        template <int Kind>
        static std::int32_t __fastcall MessageHook(std::uintptr_t quest, std::uintptr_t unused, std::uintptr_t message);
        static inline UpdateFunction originalUpdates[3]{};    // convoy, reach, destroy
        static inline MessageFunction originalMessages[4]{};  // every kind's base, convoy, reach, destroy
        static std::uintptr_t FindQuest(int questId);  // 0: no job
        static EngineProtocolDynamicQuest Read(std::uintptr_t quest);
        static std::int32_t TypeOf(std::uintptr_t quest, int questId);
        // the vehicles that count for this job (null: the player's own)
        static const std::vector<std::int32_t>* FindVehicles(std::uintptr_t quest);

        static inline SetStatusFunction originalSetStatus = nullptr;
        static inline std::uintptr_t originalCreate = 0;  // a CreateFunction
        static inline FinishFunction originalFinish = nullptr;
        static inline std::uintptr_t originalReachVehicle = 0;   // a ReachVehicleFunction
        static inline std::uintptr_t originalKillSource = 0;     // a KillSourceFunction
        static inline CountKillFunction originalCountKill = nullptr;
        static inline std::uintptr_t originalConvoyVehicle = 0;  // a ConvoyVehicleFunction

        static inline std::map<int, std::int32_t> createdTypes;               // job id -> its type (game thread)
        static inline std::map<int, std::vector<std::int32_t>> vehiclesByQuest;  // game thread
        // The jobs whose kinds' code does nothing here (SetLogicDisabled), each with the reward line it had
        // before. Game thread only.
        static inline std::map<int, std::uint8_t> logicDisabledQuestIds;
        // the vehicle death that runs now: its killer, and whether it is the player's own vehicle
        // (only the player's own runs the game's own count for the hunts)
        static inline std::int32_t killerId = -1;
        static inline bool killerIsPlayer = false;
    };
}
