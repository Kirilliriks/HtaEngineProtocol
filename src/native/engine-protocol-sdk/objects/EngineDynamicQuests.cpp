// EngineDynamicQuests.cpp

#include "objects/EngineDynamicQuests.h"

#include "EngineProtocol.h"

DynamicQuest DynamicQuest::FromApi(const EngineProtocolDynamicQuest& quest)
{
    DynamicQuest result;
    result.id = quest.questId;
    result.type = quest.type;
    result.className = quest.className != nullptr ? quest.className : "";
    result.status = static_cast<Status>(quest.status);
    result.hirerId = quest.hirerId;
    result.targetId = quest.targetId;
    result.reward = quest.reward;
    return result;
}

std::vector<DynamicQuest> EngineDynamicQuests::GetAll()
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    const std::int32_t count = api.GetDynamicQuests(nullptr, 0);
    if (count <= 0)
    {
        return {};
    }
    std::vector<EngineProtocolDynamicQuest> read(static_cast<std::size_t>(count));
    const std::int32_t got = api.GetDynamicQuests(read.data(), count);
    read.resize(static_cast<std::size_t>(got > 0 && got < count ? got : count));
    std::vector<DynamicQuest> quests;
    quests.reserve(read.size());
    for (const EngineProtocolDynamicQuest& quest : read)
    {
        quests.push_back(DynamicQuest::FromApi(quest));
    }
    return quests;
}

std::optional<DynamicQuest> EngineDynamicQuests::Find(int questId)
{
    EngineProtocolDynamicQuest quest{};
    if (EngineProtocol::GetApi().GetDynamicQuest(questId, &quest) == 0)
    {
        return std::nullopt;
    }
    return DynamicQuest::FromApi(quest);
}

int EngineDynamicQuests::Create(int type, int targetId, int hirerId, int reward)
{
    return EngineProtocol::GetApi().CreateDynamicQuest(type, targetId, hirerId, reward);
}

bool EngineDynamicQuests::SetStatus(int questId, DynamicQuest::Status status)
{
    return EngineProtocol::GetApi().SetDynamicQuestStatus(questId, static_cast<EngineProtocolDynamicQuestStatus>(status)) !=
           0;
}

bool EngineDynamicQuests::SetLogicDisabled(int questId, bool disabled)
{
    return EngineProtocol::GetApi().SetDynamicQuestLogicDisabled(questId, disabled ? 1 : 0) != 0;
}

bool EngineDynamicQuests::Fail(int questId)
{
    return EngineProtocol::GetApi().FailDynamicQuest(questId) != 0;
}

bool EngineDynamicQuests::SetConvoyTeamKept(int questId, bool kept)
{
    return EngineProtocol::GetApi().SetConvoyTeamKept(questId, kept ? 1 : 0) != 0;
}

bool EngineDynamicQuests::SetVehicles(int questId, const std::vector<std::int32_t>& vehicleIds)
{
    return EngineProtocol::GetApi().SetDynamicQuestVehicles(questId, vehicleIds.data(),
                                                            static_cast<std::int32_t>(vehicleIds.size())) != 0;
}

std::optional<float> EngineDynamicQuests::GetHuntTime(int questId)
{
    float seconds = 0.0f;
    return EngineProtocol::GetApi().GetDynamicQuestHuntTime(questId, &seconds) != 0 ? std::optional<float>(seconds)
                                                                                    : std::nullopt;
}

bool EngineDynamicQuests::SetHuntTime(int questId, float seconds)
{
    return EngineProtocol::GetApi().SetDynamicQuestHuntTime(questId, seconds) != 0;
}
