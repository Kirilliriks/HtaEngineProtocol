// Story.h
//
// The rest of the player's story besides the quests (Quests): the quest items (the player's
// list of their prototype names, Lua g_Player:AddQuestItem / RemoveQuestItem), the npcs' spoken
// counts (Lua npc:SetSpokenCount, which the dialogs' conditions ask), the triggers' variables
// (Lua trigger:SetVar; the scripts' SetVar keeps the story's on the trigger "GlobalVar"), the
// journal (Lua Journal:AddHistory / AddBook) and the map's knowledge (Lua LevelInfoManager:
// AddKnownLevel / AddVisibilityCircleForLevel / AddVisibilityRectForLevel).
//
// Patched for the events: the quest items' add and remove raise QuestItemChangeEvent before
// (a listener may block it) and after; the Lua bindings raise NpcSpokenCountChangedEvent,
// TriggerVariableChangedEvent and MapKnowledgeAddedEvent after they ran, JournalEntryEvent before
// (a listener may block it). The journal's two lists are read and written whole as the save does
// (SaveJournal, LoadJournal).

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace hta
{
    struct TriggerVariableNode;
}

namespace Engine
{
    class Story
    {
    public:
        Story() = delete;

        static bool InstallQuestItems(std::string& errorMessage);
        static bool InstallSpokenCounts(std::string& errorMessage);
        static bool InstallVariables(std::string& errorMessage);
        static bool InstallMapKnowledge(std::string& errorMessage);
        static bool InstallJournal(std::string& errorMessage);

        // The player's quest items' names into names, up to capacity; how many there are, -1
        // without a player.
        static int GetQuestItems(const char** names, int capacity);

        // Adds or removes a quest item as the game does, without the event. False when it did not
        // (no player; the game logs the rest).
        static bool ChangeQuestItem(const char* prototypeName, bool add);

        // The trigger's variables into variables, up to capacity; how many it has, -1 for no trigger.
        static int GetTriggerVariables(int triggerObjectId, EngineProtocolTriggerVariable* variables, int capacity);

        // The journal's histories or books (kind) as the game's save writes them (ObjectXml::SaveWindow of
        // their window), and such text loaded back in place of what the journal holds; nothing / false
        // when it cannot (logged).
        static std::optional<std::string> SaveJournal(EngineProtocolJournalEntryKind kind);
        static bool LoadJournal(EngineProtocolJournalEntryKind kind, std::string_view text);

    private:
        // bool __thiscall (Player*)::AddQuestItem / RemoveQuestItem(const CStr& prototypeName), ret 0x4
        using QuestItemFunction = std::int32_t(__fastcall*)(std::uintptr_t player, std::uintptr_t unused,
                                                            std::uintptr_t prototypeName);
        // int __thiscall n_*(sArgStack& arguments) - a Lua binding
        using BindingFunction = std::int32_t(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);

        template <EngineProtocolQuestItemAction Action>
        static std::int32_t __fastcall QuestItemHook(std::uintptr_t player, std::uintptr_t unused,
                                                     std::uintptr_t prototypeName);
        static std::int32_t __fastcall SetSpokenCountHook(std::uintptr_t arguments, std::uintptr_t unused);
        static std::int32_t __fastcall SetVariableHook(std::uintptr_t arguments, std::uintptr_t unused);
        template <EngineProtocolMapKnowledgeKind Kind>
        static std::int32_t __fastcall MapKnowledgeHook(std::uintptr_t arguments, std::uintptr_t unused);
        template <EngineProtocolJournalEntryKind Kind>
        static std::int32_t __fastcall JournalHook(std::uintptr_t arguments, std::uintptr_t unused);

        // The binding's object argument (argument 0) of this class name (an address in hta.exe),
        // and its other arguments by index (their getters in the arguments' function table).
        static std::uintptr_t GetObjectArgument(std::uintptr_t arguments, std::uintptr_t className);
        static std::string GetStringArgument(std::uintptr_t arguments, std::int32_t index);
        static QuestItemFunction GetQuestItemFunction(EngineProtocolQuestItemAction action);
        static EngineProtocolTriggerVariable ReadVariable(const hta::TriggerVariableNode& node);

        static inline QuestItemFunction originalAddQuestItem = nullptr;
        static inline QuestItemFunction originalRemoveQuestItem = nullptr;
        static inline BindingFunction originalSetSpokenCount = nullptr;
        static inline BindingFunction originalSetVariable = nullptr;
        static inline BindingFunction originalAddKnownLevel = nullptr;
        static inline BindingFunction originalAddVisibilityCircle = nullptr;
        static inline BindingFunction originalAddVisibilityRect = nullptr;
        static inline BindingFunction originalAddHistory = nullptr;
        static inline BindingFunction originalAddBook = nullptr;
    };
}
