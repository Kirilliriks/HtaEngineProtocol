// Quests.h
//
// The quests (data\gamedata\quests.xml, "truxx\Server\QuestState.cpp"): the QuestManager knows them
// by name and id, the QuestStateManager keeps each one's state (can be given, taken, complete
// status, take time) and is saved with the game. A state changes only through a few engine
// functions: the changes by name (what Lua TakeQuest, CompleteQuest, FailQuest ... do, then a
// recalculation of the quests that follow), a taken quest's time running out, and the load of
// every state (a saved game, a new game's start). After a change one of three notifications runs
// (taken, complete status changed, can be given): it runs the quest's Lua script and posts the
// quest log's message.
//
// Patched for the events: the notifications and the load raise QuestStateChangedEvent, the changes
// by name and the time out QuestChangeEvent (a listener may block them), the quest scripts'
// runner QuestScriptEvent before (a listener may block a script) and after. SetState writes a state as another
// game had it, with the game's own notifications but without the scripts and the events. ShowInLog
// puts a quest's state into the quest log as a saved game's load does (its UI messages only).

#pragma once

#include "EngineProtocolApi.h"

#include <array>
#include <cstdint>
#include <string>

namespace Engine
{
    class Quests
    {
    public:
        Quests() = delete;

        static bool Install(std::string& errorMessage);
        static bool InstallChanges(std::string& errorMessage);
        static bool InstallScripts(std::string& errorMessage);

        // Every quest's state (by id) into states, up to capacity; how many quests there are, -1
        // without a level.
        static int GetStates(EngineProtocolQuestState* states, int capacity);

        // Writes the state of the quest named state.questName; notify: the game's notifications of
        // what changed (the quest log's lines), never the quest's scripts; no event. False (logged)
        // without a level, for an unknown quest, or when the scripts could not be patched.
        static bool SetState(const EngineProtocolQuestState& state, bool notify);

        // The quest named questName gets its quest log lines as a saved game's load gives them
        // (the game's own QuestState function: "taken" when taken, then "complete" or "failed"),
        // from its state as it is; no script, no event. False (logged) without a level or for an
        // unknown quest.
        static bool ShowInLog(const char* questName);

    private:
        static constexpr std::size_t NotificationCount = 3;  // EngineProtocolQuestChangeKind Taken .. CanBeGiven
        static constexpr std::size_t ActionCount = 5;        // EngineProtocolQuestAction Take .. FailIfTaken

        // void __thiscall (QuestStateManager*)(int questId), ret 0x4
        using NotificationFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, std::int32_t questId);
        // bool __thiscall (QuestStateManager*)::Load(xml node, ...), ret 0x8
        using LoadFunction = bool(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t node,
                                               std::uintptr_t argument);
        // void __thiscall (QuestStateManager*)(const char* name), ret 0x4
        using ByNameFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, const char* name);
        // int __thiscall (QuestStateManager*)::RunQuestScript(const CStr* script, const CStr* chunkName), ret 0x8
        using RunScriptFunction = std::int32_t(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused,
                                                            std::uintptr_t script, std::uintptr_t chunkName);
        // bool __thiscall (QuestState*)::ShowInLog()
        using ShowInLogFunction = bool(__fastcall*)(std::uintptr_t state, std::uintptr_t unused);

        template <std::size_t Kind>
        static void __fastcall NotificationHook(std::uintptr_t manager, std::uintptr_t unused, std::int32_t questId);
        static bool __fastcall LoadHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t node,
                                        std::uintptr_t argument);
        template <std::size_t Action>
        static void __fastcall ByNameHook(std::uintptr_t manager, std::uintptr_t unused, const char* name);
        // replaces the time-out's call of the complete status notification (its status is set already)
        static void __fastcall TimeOutCallHook(std::uintptr_t manager, std::uintptr_t unused, std::int32_t questId);
        static std::int32_t __fastcall RunScriptHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t script,
                                                     std::uintptr_t chunkName);

        static std::uintptr_t GetManager();
        // The QuestState of this id (0: none) and the one of this name (0: unknown).
        static std::uintptr_t GetState(std::uintptr_t manager, std::int32_t questId);
        static std::uintptr_t FindState(std::uintptr_t manager, const char* name);
        static const char* GetName(std::int32_t questId);
        static EngineProtocolQuestState ReadState(std::uintptr_t state);
        // The notification without its hook (no event).
        static void Notify(std::size_t kind, std::uintptr_t manager, std::int32_t questId);

        static inline std::array<NotificationFunction, NotificationCount> originalNotifications{};
        static inline LoadFunction originalLoad = nullptr;
        static inline std::array<ByNameFunction, ActionCount> originalByName{};
        static inline NotificationFunction originalTimeOutCall = nullptr;
        static inline RunScriptFunction originalRunScript = nullptr;
        static inline bool suppressingScripts = false;  // SetState: no script runs
    };
}
