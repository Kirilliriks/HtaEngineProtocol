// EngineQuests.cpp

#include "objects/EngineQuests.h"

#include "EngineProtocol.h"

QuestState QuestState::FromApi(const EngineProtocolQuestState& state)
{
    QuestState result;
    result.id = state.questId;
    result.name = state.questName != nullptr ? state.questName : "";
    result.canBeGiven = state.canBeGiven != 0;
    result.taken = state.taken != 0;
    result.completeStatus = static_cast<CompleteStatus>(state.completeStatus);
    result.takeTime = state.takeTime;
    return result;
}

std::vector<QuestState> EngineQuests::GetAll()
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    const std::int32_t count = api.GetQuestStates(nullptr, 0);
    if (count <= 0)
    {
        return {};
    }
    std::vector<EngineProtocolQuestState> states(static_cast<std::size_t>(count));
    const std::int32_t read = api.GetQuestStates(states.data(), count);
    states.resize(static_cast<std::size_t>(read > 0 && read < count ? read : count));
    std::vector<QuestState> quests;
    quests.reserve(states.size());
    for (const EngineProtocolQuestState& state : states)
    {
        quests.push_back(QuestState::FromApi(state));
    }
    return quests;
}

bool EngineQuests::SetState(const QuestState& state, bool notify)
{
    EngineProtocolQuestState apiState{};
    apiState.questId = state.id;
    apiState.questName = state.name.c_str();
    apiState.canBeGiven = state.canBeGiven ? 1 : 0;
    apiState.taken = state.taken ? 1 : 0;
    apiState.completeStatus = static_cast<EngineProtocolQuestCompleteStatus>(state.completeStatus);
    apiState.takeTime = state.takeTime;
    return EngineProtocol::GetApi().SetQuestState(&apiState, notify ? 1 : 0) != 0;
}

bool EngineQuests::ShowInLog(const std::string& questName)
{
    return EngineProtocol::GetApi().ShowQuestInLog(questName.c_str()) != 0;
}

std::vector<std::string> EngineQuests::GetQuestItems()
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    const std::int32_t count = api.GetQuestItems(nullptr, 0);
    if (count <= 0)
    {
        return {};
    }
    std::vector<const char*> names(static_cast<std::size_t>(count), nullptr);
    const std::int32_t read = api.GetQuestItems(names.data(), count);
    std::vector<std::string> items;
    for (std::int32_t index = 0; index < read && index < count; ++index)
    {
        items.emplace_back(names[static_cast<std::size_t>(index)] != nullptr ? names[static_cast<std::size_t>(index)] : "");
    }
    return items;
}

bool EngineQuests::ChangeQuestItem(const std::string& prototypeName, bool add)
{
    return EngineProtocol::GetApi().ChangeQuestItem(prototypeName.c_str(), add ? 1 : 0) != 0;
}

std::optional<std::string> EngineQuests::SaveJournal(EngineProtocolJournalEntryKind kind)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    const std::int32_t length = api.SaveJournalXml(kind, nullptr, 0);
    if (length < 0)
    {
        return std::nullopt;
    }
    std::string text(static_cast<std::size_t>(length), '\0');
    if (api.SaveJournalXml(kind, text.data(), length) != length)
    {
        return std::nullopt;  // it changed in between (not on the game thread)
    }
    return text;
}

bool EngineQuests::LoadJournal(EngineProtocolJournalEntryKind kind, std::string_view text)
{
    return EngineProtocol::GetApi().LoadJournalXml(kind, text.data(), static_cast<std::int32_t>(text.size())) != 0;
}
