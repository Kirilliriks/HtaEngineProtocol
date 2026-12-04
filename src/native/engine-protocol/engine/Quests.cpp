// Quests.cpp

#include "engine/Quests.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Quests/QuestInfo.h"
#include "truxx/Server/Quests/QuestManager.h"
#include "truxx/Server/Quests/QuestState.h"
#include "truxx/Server/Quests/QuestStateManager.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"

#include <algorithm>
#include <utility>

namespace Engine
{
    namespace
    {
        // a quest's name or script longer than this is not read (the game's are far shorter)
        constexpr std::size_t MaximumNameLength = 256;
        // more quests than this are not looked at (quests.xml has a few hundred)
        constexpr std::int32_t MaximumQuests = 16384;

    }

    bool Quests::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.questTaken, &NotificationHook<EngineProtocolQuestChangeKind_Taken>,
                                    originalNotifications[EngineProtocolQuestChangeKind_Taken], errorMessage) &&
               CodePatcher::Install(hooks.questCompleteStatusChanged,
                                    &NotificationHook<EngineProtocolQuestChangeKind_CompleteStatus>,
                                    originalNotifications[EngineProtocolQuestChangeKind_CompleteStatus], errorMessage) &&
               CodePatcher::Install(hooks.questCanBeGiven, &NotificationHook<EngineProtocolQuestChangeKind_CanBeGiven>,
                                    originalNotifications[EngineProtocolQuestChangeKind_CanBeGiven], errorMessage) &&
               CodePatcher::Install(hooks.questStatesLoad, &LoadHook, originalLoad, errorMessage);
    }

    bool Quests::InstallChanges(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (!CodePatcher::Install(hooks.takeQuestByName, &ByNameHook<EngineProtocolQuestAction_Take>,
                                  originalByName[EngineProtocolQuestAction_Take], errorMessage) ||
            !CodePatcher::Install(hooks.completeQuestByName, &ByNameHook<EngineProtocolQuestAction_Complete>,
                                  originalByName[EngineProtocolQuestAction_Complete], errorMessage) ||
            !CodePatcher::Install(hooks.completeQuestIfTakenByName, &ByNameHook<EngineProtocolQuestAction_CompleteIfTaken>,
                                  originalByName[EngineProtocolQuestAction_CompleteIfTaken], errorMessage) ||
            !CodePatcher::Install(hooks.failQuestByName, &ByNameHook<EngineProtocolQuestAction_Fail>,
                                  originalByName[EngineProtocolQuestAction_Fail], errorMessage) ||
            !CodePatcher::Install(hooks.failQuestIfTakenByName, &ByNameHook<EngineProtocolQuestAction_FailIfTaken>,
                                  originalByName[EngineProtocolQuestAction_FailIfTaken], errorMessage))
        {
            return false;
        }
        return originalTimeOutCall != nullptr ||
               CodePatcher::InstallCall(hooks.questTimeOutCall, &TimeOutCallHook, originalTimeOutCall, errorMessage);
    }

    bool Quests::InstallScripts(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.runQuestScript, &RunScriptHook, originalRunScript,
                                    errorMessage);
    }

    // Before the notification: its script's own changes follow as their own events.
    template <std::size_t Kind>
    void __fastcall Quests::NotificationHook(std::uintptr_t manager, std::uintptr_t unused, std::int32_t questId)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_QuestStateChanged))
        {
            if (const std::uintptr_t state = GetState(manager, questId); state != 0)
            {
                EngineProtocolQuestStateChangedEvent event{static_cast<EngineProtocolQuestChangeKind>(Kind),
                                                           ReadState(state)};
                EventDispatcher::Dispatch(EngineProtocolEvent_QuestStateChanged, &event);
            }
        }
        originalNotifications[Kind](manager, unused, questId);
    }

    bool __fastcall Quests::LoadHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t node,
                                     std::uintptr_t argument)
    {
        const bool loaded = originalLoad(manager, unused, node, argument);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_QuestStateChanged))
        {
            EngineProtocolQuestStateChangedEvent event{};
            event.change = EngineProtocolQuestChangeKind_Loaded;
            event.state.questId = -1;
            event.state.questName = "";
            EventDispatcher::Dispatch(EngineProtocolEvent_QuestStateChanged, &event);
        }
        return loaded;
    }

    template <std::size_t Action>
    void __fastcall Quests::ByNameHook(std::uintptr_t manager, std::uintptr_t unused, const char* name)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_QuestChange))
        {
            const std::uintptr_t state = name != nullptr ? FindState(manager, name) : 0;
            EngineProtocolQuestChangeEvent event{
                static_cast<EngineProtocolQuestAction>(Action),
                state != 0 ? hta::QuestState::At(state)->questId : -1,
                name != nullptr ? name : ""};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_QuestChange, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalByName[Action](manager, unused, name);
    }

    // The time out has set the status (failed) and calls the notification: blocked, the status is
    // put back (it was "not complete", the time out's condition) and the notification is skipped.
    void __fastcall Quests::TimeOutCallHook(std::uintptr_t manager, std::uintptr_t unused, std::int32_t questId)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_QuestChange))
        {
            EngineProtocolQuestChangeEvent event{EngineProtocolQuestAction_TimeOut, questId, GetName(questId)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_QuestChange, &event) == EngineProtocolEventResult_Block)
            {
                if (const std::uintptr_t state = GetState(manager, questId); state != 0)
                {
                    hta::QuestState::At(state)->completeStatus = EngineProtocolQuestCompleteStatus_NotComplete;
                }
                return;
            }
        }
        originalTimeOutCall(manager, unused, questId);
    }

    std::int32_t __fastcall Quests::RunScriptHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t script,
                                                  std::uintptr_t chunkName)
    {
        if (suppressingScripts)
        {
            return 1;  // the callers do not look at it
        }
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_QuestScript))
        {
            return originalRunScript(manager, unused, script, chunkName);
        }
        EngineProtocolQuestScriptEvent event{EngineString::GetText(script), EngineString::GetText(chunkName),
                                             EngineProtocolWorkshopServiceStage_Before};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_QuestScript, &event) == EngineProtocolEventResult_Block)
        {
            return 1;
        }
        const std::int32_t result = originalRunScript(manager, unused, script, chunkName);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_QuestScript, &event);
        return result;
    }

    int Quests::GetStates(EngineProtocolQuestState* states, int capacity)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0)
        {
            return -1;
        }
        const auto begin = reinterpret_cast<std::uintptr_t>(hta::QuestStateManager::At(manager)->statesBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(hta::QuestStateManager::At(manager)->statesEnd);
        const std::int32_t count =
            begin != 0 && end > begin ? std::min<std::int32_t>(static_cast<std::int32_t>((end - begin) / 4), MaximumQuests) : 0;
        for (std::int32_t questId = 0; questId < count && questId < capacity && states != nullptr; ++questId)
        {
            const std::uintptr_t state = GetState(manager, questId);
            if (state != 0)
            {
                states[questId] = ReadState(state);
            }
            else
            {
                states[questId] = EngineProtocolQuestState{questId, GetName(questId), 0, 0,
                                                           EngineProtocolQuestCompleteStatus_NotComplete, 0};
            }
        }
        return count;
    }

    bool Quests::SetState(const EngineProtocolQuestState& wanted, bool notify)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || wanted.questName == nullptr)
        {
            Log::Write("quests: no quest state set (no level)");
            return false;
        }
        const std::uintptr_t state = FindState(manager, wanted.questName);
        if (state == 0)
        {
            Log::Write("quests: no quest '{}' to set", wanted.questName);
            return false;
        }
        if (std::string errorMessage; !InstallScripts(errorMessage))
        {
            Log::Write("quests: quest states cannot be set without their scripts: {}", errorMessage);
            return false;
        }
        const EngineProtocolQuestState before = ReadState(state);
        const bool canBeGiven = wanted.canBeGiven != 0;
        const bool taken = wanted.taken != 0;
        hta::QuestState& game = *hta::QuestState::At(state);
        game.canBeGiven = canBeGiven ? 1 : 0;
        game.takeTime = wanted.takeTime;
        game.taken = taken ? 1 : 0;
        game.completeStatus = wanted.completeStatus;
        if (!notify)
        {
            return true;
        }
        const bool wasSuppressing = std::exchange(suppressingScripts, true);
        if (canBeGiven && before.canBeGiven == 0)
        {
            Notify(EngineProtocolQuestChangeKind_CanBeGiven, manager, before.questId);
        }
        if (taken && before.taken == 0)
        {
            Notify(EngineProtocolQuestChangeKind_Taken, manager, before.questId);
        }
        if (wanted.completeStatus != before.completeStatus &&
            wanted.completeStatus != EngineProtocolQuestCompleteStatus_NotComplete)
        {
            Notify(EngineProtocolQuestChangeKind_CompleteStatus, manager, before.questId);
        }
        suppressingScripts = wasSuppressing;
        return true;
    }

    bool Quests::ShowInLog(const char* questName)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || questName == nullptr)
        {
            Log::Write("quests: no quest shown in the quest log (no level)");
            return false;
        }
        const std::uintptr_t state = FindState(manager, questName);
        if (state == 0)
        {
            Log::Write("quests: no quest '{}' to show in the quest log", questName);
            return false;
        }
        hta::QuestState::At(state)->ShowInLog();
        return true;
    }

    std::uintptr_t Quests::GetManager()
    {
        return reinterpret_cast<std::uintptr_t>(hta::QuestStateManager::Instance());
    }

    std::uintptr_t Quests::GetState(std::uintptr_t manager, std::int32_t questId)
    {
        const hta::QuestStateManager& states = *hta::QuestStateManager::At(manager);
        if (states.statesBegin == nullptr || questId < 0 || questId >= states.statesEnd - states.statesBegin)
        {
            return 0;
        }
        return reinterpret_cast<std::uintptr_t>(states.statesBegin[questId]);
    }

    std::uintptr_t Quests::FindState(std::uintptr_t manager, const char* name)
    {
        return reinterpret_cast<std::uintptr_t>(hta::QuestStateManager::At(manager)->FindState(name));
    }

    const char* Quests::GetName(std::int32_t questId)
    {
        hta::QuestManager* const questManager = hta::QuestManager::Instance();
        const hta::QuestInfo* const info = questManager != nullptr && questId >= 0 ? questManager->GetQuest(questId) : nullptr;
        if (info == nullptr)
        {
            return "";
        }
        const auto name = reinterpret_cast<std::uintptr_t>(info->name);
        return name != 0 && !EngineMemory::ReadText(name, MaximumNameLength).empty() ? reinterpret_cast<const char*>(name)
                                                                                      : "";
    }

    EngineProtocolQuestState Quests::ReadState(std::uintptr_t state)
    {
        const hta::QuestState& game = *hta::QuestState::At(state);
        EngineProtocolQuestState result{};
        result.questId = game.questId;
        result.questName = GetName(result.questId);
        result.canBeGiven = game.canBeGiven != 0 ? 1 : 0;
        result.taken = game.taken != 0 ? 1 : 0;
        result.completeStatus = game.completeStatus;
        result.takeTime = game.takeTime;
        return result;
    }

    void Quests::Notify(std::size_t kind, std::uintptr_t manager, std::int32_t questId)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        NotificationFunction function = originalNotifications[kind];
        if (function == nullptr)
        {
            const Protocol::PatchedFunction& patched = kind == EngineProtocolQuestChangeKind_Taken ? hooks.questTaken
                                                       : kind == EngineProtocolQuestChangeKind_CompleteStatus
                                                           ? hooks.questCompleteStatusChanged
                                                           : hooks.questCanBeGiven;
            function = reinterpret_cast<NotificationFunction>(patched.address);
        }
        function(manager, 0, questId);
    }
}
