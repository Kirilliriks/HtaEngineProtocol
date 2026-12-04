// EngineQuests.h
//
// The quests of data\gamedata\quests.xml and their state in the game (the QuestStateManager,
// saved with the game): whether each can be given, whether the player took it, whether it is
// complete or failed. QuestStateChangedEvent says when one changed, QuestChangeEvent when
// something is about to change one (a listener may block it), QuestScriptEvent when a quest's
// script is about to run and when it ran. And the player's quest items (item prototypes with a "QUEST_ITEM"
// resource, kept by name apart from the trunk); QuestItemChangeEvent before and after one comes
// or goes. And the journal's histories and books, whole, as the game's save writes them.
//
//     for (const QuestState& quest : EngineQuests::GetAll()) ...
//     EngineQuests::SetState(hostQuest, true);  // as another game has it; the quest log shows it
//     EngineQuests::ShowInLog(hostQuest.name);  // after a silent SetState: its lines, as a load gives them
//     EngineQuests::ChangeQuestItem("q_Disk1", true);
//
// Game thread only, like every engine object.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct QuestState
{
    enum class CompleteStatus : std::int32_t  // EngineProtocolQuestCompleteStatus
    {
        NotComplete = EngineProtocolQuestCompleteStatus_NotComplete,
        Complete = EngineProtocolQuestCompleteStatus_Complete,
        Failed = EngineProtocolQuestCompleteStatus_Failed,
    };

    int id = -1;       // the QuestManager's index of its name
    std::string name;  // the same in every game with the same data
    bool canBeGiven = false;
    bool taken = false;
    CompleteStatus completeStatus = CompleteStatus::NotComplete;
    std::int64_t takeTime = 0;  // the game time it was taken at (EngineGame::GetGameTime); 0: never

    // The C struct of the API (its name: the engine's text, copied).
    static QuestState FromApi(const EngineProtocolQuestState& state);
};

class EngineQuests
{
public:
    EngineQuests() = delete;

    // Every quest's state, by id; empty without a level.
    static std::vector<QuestState> GetAll();

    // Writes the state of the quest state.name (its id is not read). notify: the game shows the
    // change as its own (a quest taken, complete or failed gets its line in the quest log and on
    // the screen); false: written silently. Never runs the quest's scripts and raises no event.
    // False without a level, for an unknown quest, or when it cannot (logged by EngineProtocol).
    static bool SetState(const QuestState& state, bool notify);

    // The quest gets its lines in the quest log as a saved game's load gives them, from its state
    // as it is ("taken" when taken, then "complete" or "failed"): for states written silently. No
    // script, no event. False without a level or for an unknown quest (logged by EngineProtocol).
    static bool ShowInLog(const std::string& questName);

    // The player's quest items' prototype names, in their order (one may come twice); empty
    // without a player.
    static std::vector<std::string> GetQuestItems();

    // Adds (add) or removes (the first of that name) a quest item as Lua g_Player:AddQuestItem /
    // RemoveQuestItem do, without QuestItemChangeEvent. False when it did not (no player, an
    // unknown prototype, none to remove; the game logs it).
    static bool ChangeQuestItem(const std::string& prototypeName, bool add);

    // The journal's histories (EngineProtocolJournalEntryKind_History) or books (_Book) as the game's
    // save writes them (its XML of that list); nothing when they cannot be read (logged by
    // EngineProtocol). LoadJournal: such text in place of the list, as a saved game's load gives it
    // (silently, no JournalEntryEvent); false when it failed.
    static std::optional<std::string> SaveJournal(EngineProtocolJournalEntryKind kind);
    static bool LoadJournal(EngineProtocolJournalEntryKind kind, std::string_view text);
};
