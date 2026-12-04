// EngineDynamicQuests.h
//
// The towns' jobs (dynamic quests): objects of their own, one a town makes now and then (its npc
// offers the ones not taken), taken, done (the player gets the reward), failed or removed.
// DynamicQuestCreateEvent says when one is made, DynamicQuestStatusEvent when one changes its
// status, DynamicQuestFinishEvent when a hunt's time is over (each before: a listener may block
// it, and after).
//
//     for (const DynamicQuest& job : EngineDynamicQuests::GetAll()) ...
//     const int jobId = EngineDynamicQuests::Create(hostJob.type, targetId, townId, hostJob.reward);
//     EngineDynamicQuests::SetStatus(jobId, DynamicQuest::Status::Taken);
//     EngineDynamicQuests::SetVehicles(jobId, {ownTruckId, friendTruckId});  // they count as the player's
//
// Game thread only, like every engine object.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct DynamicQuest
{
    enum class Status : std::int32_t  // EngineProtocolDynamicQuestStatus
    {
        NotTaken = EngineProtocolDynamicQuestStatus_NotTaken,
        Taken = EngineProtocolDynamicQuestStatus_Taken,
        Done = EngineProtocolDynamicQuestStatus_Done,
        Failed = EngineProtocolDynamicQuestStatus_Failed,
        Removed = EngineProtocolDynamicQuestStatus_Removed,  // it leaves the game with this change
    };

    int id = -1;            // its object id
    int type = -1;          // what Create makes it with (the same in every game); -1: not known
    std::string className;  // "DynamicQuestHunt", "DynamicQuestReach", ...
    Status status = Status::NotTaken;
    int hirerId = -1;       // the town that gives it
    int targetId = -1;      // what it is about: a town to reach, a vehicle to destroy, ...
    int reward = 0;         // money

    static DynamicQuest FromApi(const EngineProtocolDynamicQuest& quest);
};

class EngineDynamicQuests
{
public:
    EngineDynamicQuests() = delete;

    // Every job of the level; empty without one.
    static std::vector<DynamicQuest> GetAll();
    // The job with this object id; nothing when it is none.
    static std::optional<DynamicQuest> Find(int questId);

    // Makes a job as the game does (DynamicQuestCreateEvent): of type (a DynamicQuest's, or a
    // DynamicQuestCreateEvent's), about targetId, given by the town hirerId, with reward (below 0:
    // the game's own). Its object id, -1 when none was made (blocked, or the game could not).
    static int Create(int type, int targetId, int hirerId, int reward);

    // Changes a job's status as the game does (DynamicQuestStatusEvent: the reward of a done one,
    // a taken one's start); the game changes only a job that is not taken or taken. True when it
    // has that status now.
    static bool SetStatus(int questId, DynamicQuest::Status status);

    // The vehicles (object ids) that count as the player's for this job instead of the player's
    // own: their arrival at a reach job's target, their kills for a hunt, the nearest one's distance
    // to a convoy's escorted vehicle. Empty: the player's own again. False when it cannot (no such
    // job, or not in this game build; logged by EngineProtocol).
    static bool SetVehicles(int questId, const std::vector<std::int32_t>& vehicleIds);

    // True: another game decides the job: its kind's update and messages do nothing here
    // (a hunt's clock runs on, for its window; its end is DynamicQuestFinishEvent's), and when done it shows
    // no money line (that game pays). A job that leaves the game forgets it. False when it cannot (no such
    // job; logged by EngineProtocol).
    static bool SetLogicDisabled(int questId, bool disabled);
    // As the hirer's turning enemy fails a taken job, its failure message too (DynamicQuestStatusEvent).
    // True when it is failed now.
    static bool Fail(int questId);
    // True: the team a taken convoy made stays in the game while it has no vehicle (the game removes such a
    // team at once); false: the game's rule again. True returned: done; false: no convoy, or no team of its
    // own yet or any more.
    static bool SetConvoyTeamKept(int questId, bool kept);

    // A hunt's seconds since it was taken (it finishes at its prototype's limit); nothing when the
    // job is none or no hunt.
    static std::optional<float> GetHuntTime(int questId);
    // Sets them; false when the job is none or no hunt.
    static bool SetHuntTime(int questId, float seconds);
};
