// truxx/Server/Quests/QuestStateManager.h
//
// The game's QuestStateManager (its source file not named in hta.exe: placed by its family (?)).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct QuestState;

#pragma pack(push, 1)
    struct QuestStateManager
    {
        std::byte unknown0[0x38];
        QuestState** statesBegin;  // 0x38 quests.quest-states-begin (QuestStateManager): the quest states by quest id
        QuestState** statesEnd;  // 0x3C quests.quest-states-end (QuestStateManager)

        QuestStateManager() = delete;
        QuestStateManager(const QuestStateManager&) = delete;
        QuestStateManager& operator=(const QuestStateManager&) = delete;

        static QuestStateManager* At(std::uintptr_t address) { return reinterpret_cast<QuestStateManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // quests.find-quest-state (QuestStateManager), at the running build's address: null: no such quest
        QuestState* FindState(const char* questName) { return EngineTypes::FunctionAt<QuestState*(__thiscall*)(QuestStateManager*, const char*)>(EngineTypes::Address::QuestStateManager_FindState)(this, questName); }
        // quests.quest-state-manager-variable, the global at the running build's address
        static QuestStateManager*& Instance() { return EngineTypes::GlobalAt<QuestStateManager*>(EngineTypes::Address::QuestStateManager_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(QuestStateManager, statesBegin) == 0x38);
    static_assert(offsetof(QuestStateManager, statesEnd) == 0x3C);
}
