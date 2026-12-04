// Story.cpp

#include "engine/Story.h"

#include "protocol/Protocol.h"
#include "truxx/engine/core/AIParam.h"
#include "truxx/engine/script/sArgStack.h"
#include "truxx/Server/Objects/Player.h"
#include "truxx/Server/Objects/Trigger.h"
#include "truxx/Server/Objects/TriggerVariableNode.h"
#include "truxx/Server/Objects/Npc.h"
#include "engine/ObjContainerHooks.h"
#include "engine/ObjectXml.h"
#include "engine/UserInterface.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "objects/EngineString.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace Engine
{
    namespace
    {
        // an engine string (CStr) is 12 bytes: its text pointer, its length, an inline buffer
        constexpr std::uintptr_t EngineStringSize = 12;
        // more quest items or variables than this are not looked at
        constexpr int MaximumQuestItems = 256;
        constexpr int MaximumVariables = 1024;

        std::uintptr_t GetPlayer()
        {
            return reinterpret_cast<std::uintptr_t>(hta::Player::Instance());
        }
    }

    bool Story::InstallQuestItems(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.addQuestItem, &QuestItemHook<EngineProtocolQuestItemAction_Add>,
                                    originalAddQuestItem, errorMessage) &&
               CodePatcher::Install(hooks.removeQuestItem, &QuestItemHook<EngineProtocolQuestItemAction_Remove>,
                                    originalRemoveQuestItem, errorMessage);
    }

    bool Story::InstallSpokenCounts(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.npcLuaSetSpokenCount, &SetSpokenCountHook,
                                    originalSetSpokenCount, errorMessage);
    }

    bool Story::InstallVariables(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.triggerLuaSetVariable, &SetVariableHook, originalSetVariable,
                                    errorMessage);
    }

    bool Story::InstallMapKnowledge(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.mapLuaAddKnownLevel, &MapKnowledgeHook<EngineProtocolMapKnowledgeKind_KnownLevel>,
                                    originalAddKnownLevel, errorMessage) &&
               CodePatcher::Install(hooks.mapLuaAddVisibilityCircle, &MapKnowledgeHook<EngineProtocolMapKnowledgeKind_Circle>,
                                    originalAddVisibilityCircle, errorMessage) &&
               CodePatcher::Install(hooks.mapLuaAddVisibilityRect, &MapKnowledgeHook<EngineProtocolMapKnowledgeKind_Rect>,
                                    originalAddVisibilityRect, errorMessage);
    }

    bool Story::InstallJournal(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.journalLuaAddHistory, &JournalHook<EngineProtocolJournalEntryKind_History>,
                                    originalAddHistory, errorMessage) &&
               CodePatcher::Install(hooks.journalLuaAddBook, &JournalHook<EngineProtocolJournalEntryKind_Book>,
                                    originalAddBook, errorMessage);
    }

    // The name is copied first: it may be the list's own element (a remove).
    template <EngineProtocolQuestItemAction Action>
    std::int32_t __fastcall Story::QuestItemHook(std::uintptr_t player, std::uintptr_t unused,
                                                 std::uintptr_t prototypeName)
    {
        const QuestItemFunction original =
            Action == EngineProtocolQuestItemAction_Add ? originalAddQuestItem : originalRemoveQuestItem;
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_QuestItemChange))
        {
            return original(player, unused, prototypeName);
        }
        const std::string name = EngineString::GetText(prototypeName);
        EngineProtocolQuestItemChangeEvent event{Action, name.c_str(), EngineProtocolWorkshopServiceStage_Before, 0};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_QuestItemChange, &event) == EngineProtocolEventResult_Block)
        {
            return 1;  // as if it worked (a saved player's load logs a failed add)
        }
        const std::int32_t result = original(player, unused, prototypeName);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        event.done = (result & 0xFF) != 0 ? 1 : 0;  // a bool in al
        EventDispatcher::Dispatch(EngineProtocolEvent_QuestItemChange, &event);
        return result;
    }

    // The npc and its count are read after the binding wrote it (its argument 0, the field).
    std::int32_t __fastcall Story::SetSpokenCountHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        const std::int32_t result = originalSetSpokenCount(arguments, unused);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_NpcSpokenCountChanged))
        {
            const std::uintptr_t npc = GetObjectArgument(arguments, Protocol::Get().story.npcClassName);
            if (npc != 0)
            {
                EngineProtocolNpcSpokenCountChangedEvent event{
                    EngineObject::At(npc)->GetId(),
                    hta::Npc::At(npc)->spokenCount};
                EventDispatcher::Dispatch(EngineProtocolEvent_NpcSpokenCountChanged, &event);
            }
        }
        return result;
    }

    // The name is read before the binding runs (argument 1; the binding reads it the same way).
    std::int32_t __fastcall Story::SetVariableHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_TriggerVariableChanged))
        {
            return originalSetVariable(arguments, unused);
        }
        const std::string name = GetStringArgument(arguments, 1);
        const std::int32_t result = originalSetVariable(arguments, unused);
        const std::uintptr_t trigger = GetObjectArgument(arguments, Protocol::Get().story.triggerClassName);
        if (trigger != 0)
        {
            EngineProtocolTriggerVariableChangedEvent event{EngineObject::At(trigger)->GetId(), name.c_str()};
            EventDispatcher::Dispatch(EngineProtocolEvent_TriggerVariableChanged, &event);
        }
        return result;
    }

    // The arguments are read before the binding runs, as it reads them (level 1; circle: origin 2,
    // radius 3; rect: x0 2, y0 3, width 4, height 5); the event follows its run.
    template <EngineProtocolMapKnowledgeKind Kind>
    std::int32_t __fastcall Story::MapKnowledgeHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        const BindingFunction original = Kind == EngineProtocolMapKnowledgeKind_KnownLevel ? originalAddKnownLevel
                                         : Kind == EngineProtocolMapKnowledgeKind_Circle   ? originalAddVisibilityCircle
                                                                                          : originalAddVisibilityRect;
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_MapKnowledgeAdded))
        {
            return original(arguments, unused);
        }
        const std::string level = GetStringArgument(arguments, 1);
        EngineProtocolMapKnowledgeAddedEvent event{Kind, nullptr, {}};
        if constexpr (Kind == EngineProtocolMapKnowledgeKind_Circle)
        {
            if (const float* const origin = hta::sArgStack::At(arguments)->GetVector(2); origin != nullptr)
            {
                event.values[0] = EngineMemory::Read<float>(reinterpret_cast<std::uintptr_t>(origin));
                event.values[1] = EngineMemory::Read<float>(reinterpret_cast<std::uintptr_t>(origin) + 4);
                event.values[2] = EngineMemory::Read<float>(reinterpret_cast<std::uintptr_t>(origin) + 8);
            }
            event.values[3] = hta::sArgStack::At(arguments)->GetFloat(3);
        }
        else if constexpr (Kind == EngineProtocolMapKnowledgeKind_Rect)
        {
            for (std::int32_t index = 0; index < 4; ++index)
            {
                event.values[index] = hta::sArgStack::At(arguments)->GetFloat(index + 2);
            }
        }
        const std::int32_t result = original(arguments, unused);
        event.levelName = level.c_str();
        EventDispatcher::Dispatch(EngineProtocolEvent_MapKnowledgeAdded, &event);
        return result;
    }

    // History: text id argument 1; book: name id 1, text id 2.
    template <EngineProtocolJournalEntryKind Kind>
    std::int32_t __fastcall Story::JournalHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        const BindingFunction original =
            Kind == EngineProtocolJournalEntryKind_History ? originalAddHistory : originalAddBook;
        if (EventDispatcher::HasListeners(EngineProtocolEvent_JournalEntry))
        {
            const std::string textId = GetStringArgument(arguments, 1);
            const std::string bookTextId =
                Kind == EngineProtocolJournalEntryKind_Book ? GetStringArgument(arguments, 2) : std::string();
            EngineProtocolJournalEntryEvent event{Kind, textId.c_str(), bookTextId.c_str()};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_JournalEntry, &event) == EngineProtocolEventResult_Block)
            {
                return 1;  // what the binding returns
            }
        }
        return original(arguments, unused);
    }

    int Story::GetQuestItems(const char** names, int capacity)
    {
        const std::uintptr_t player = GetPlayer();
        if (player == 0)
        {
            return -1;
        }
        const Protocol::Story& layout = Protocol::Get().story;
        const auto begin = EngineMemory::Read<std::uintptr_t>(player + layout.questItemsBegin);
        const auto end = EngineMemory::Read<std::uintptr_t>(player + layout.questItemsEnd);
        if (begin == 0 || end <= begin)
        {
            return 0;
        }
        const int count = static_cast<int>(std::min<std::uintptr_t>((end - begin) / EngineStringSize, MaximumQuestItems));
        for (int index = 0; index < count && index < capacity && names != nullptr; ++index)
        {
            names[index] = EngineString::GetText(begin + static_cast<std::uintptr_t>(index) * EngineStringSize);
        }
        return count;
    }

    bool Story::ChangeQuestItem(const char* prototypeName, bool add)
    {
        const std::uintptr_t player = GetPlayer();
        if (player == 0 || prototypeName == nullptr)
        {
            Log::Write("story: no quest item {} (no player)", add ? "added" : "removed");
            return false;
        }
        const EngineStringArgument name{prototypeName};
        const QuestItemFunction change =
            GetQuestItemFunction(add ? EngineProtocolQuestItemAction_Add : EngineProtocolQuestItemAction_Remove);
        return (change(player, 0, reinterpret_cast<std::uintptr_t>(&name)) & 0xFF) != 0;
    }

    // In the names' order (the tree's: left, node, right).
    int Story::GetTriggerVariables(int triggerObjectId, EngineProtocolTriggerVariable* variables, int capacity)
    {
        const std::uintptr_t trigger = ObjContainerHooks::FindObject(triggerObjectId);
        if (trigger == 0 || !EngineObject::At(trigger)->IsKindOf(EngineClasses::Trigger))
        {
            return -1;
        }
        int count = 0;
        hta::ForEachNode(hta::Trigger::At(trigger)->variables, MaximumVariables, [&](const hta::TriggerVariableNode& node) {
            if (count < capacity && variables != nullptr)
            {
                variables[count] = ReadVariable(node);
            }
            ++count;
        });
        return count;
    }

    std::uintptr_t Story::GetObjectArgument(std::uintptr_t arguments, std::uintptr_t className)
    {
        return reinterpret_cast<std::uintptr_t>(
            hta::sArgStack::At(arguments)->GetObj(0, reinterpret_cast<const char*>(className)));
    }

    std::string Story::GetStringArgument(std::uintptr_t arguments, std::int32_t index)
    {
        const char* const text = hta::sArgStack::At(arguments)->GetString(index);
        return text != nullptr ? text : "";
    }

    // The original past the hook (no event), else the function itself (not patched).
    Story::QuestItemFunction Story::GetQuestItemFunction(EngineProtocolQuestItemAction action)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (action == EngineProtocolQuestItemAction_Add)
        {
            return originalAddQuestItem != nullptr ? originalAddQuestItem
                                                   : reinterpret_cast<QuestItemFunction>(hooks.addQuestItem.address);
        }
        return originalRemoveQuestItem != nullptr ? originalRemoveQuestItem
                                                  : reinterpret_cast<QuestItemFunction>(hooks.removeQuestItem.address);
    }

    EngineProtocolTriggerVariable Story::ReadVariable(const hta::TriggerVariableNode& node)
    {
        const auto value = reinterpret_cast<std::uintptr_t>(&node.value);
        EngineProtocolTriggerVariable variable{};
        variable.name = EngineString::GetText(reinterpret_cast<std::uintptr_t>(&node.name));
        variable.type = hta::AIParam::At(value)->type;
        variable.text = "";
        switch (variable.type)
        {
        case EngineProtocolVariableType_Float:
        case EngineProtocolVariableType_Vector:
        case EngineProtocolVariableType_Quaternion:
            for (std::size_t index = 0; index < std::size(variable.values); ++index)
            {
                variable.values[index] = EngineMemory::Read<float>(value + index * sizeof(float));
            }
            break;
        case EngineProtocolVariableType_Id:
            variable.id = EngineMemory::Read<std::int32_t>(value);
            break;
        case EngineProtocolVariableType_String:
            variable.text = EngineString::GetText(EngineMemory::Read<std::uintptr_t>(value));  // a pointer to an engine string
            break;
        default:
            break;  // lists and ranges: the type only
        }
        return variable;
    }

    namespace
    {
        // the window of the journal's histories or books; 0 when there is none (no interface yet)
        std::uintptr_t GetJournalWindow(EngineProtocolJournalEntryKind kind)
        {
            const Protocol::Story& layout = Protocol::Get().story;
            const int windowId = UserInterface::GetWindowId(kind == EngineProtocolJournalEntryKind_Book
                                                                ? layout.booksWindowName.c_str()
                                                                : layout.historyWindowName.c_str());
            return windowId >= 0 ? UserInterface::GetWindow(windowId) : 0;
        }
    }

    std::optional<std::string> Story::SaveJournal(EngineProtocolJournalEntryKind kind)
    {
        return ObjectXml::SaveWindow(GetJournalWindow(kind));
    }

    bool Story::LoadJournal(EngineProtocolJournalEntryKind kind, std::string_view text)
    {
        return ObjectXml::LoadWindow(GetJournalWindow(kind), text);
    }
}
