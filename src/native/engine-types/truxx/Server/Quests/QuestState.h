// truxx/Server/Quests/QuestState.h
//
// The game's QuestState (its source file not named in hta.exe: placed by its family (?)).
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
#pragma pack(push, 1)
    struct QuestState
    {
        std::int32_t questId;  // 0x0 quests.quest-state-id (QuestState)
        std::int32_t completeStatus;  // 0x4 quests.quest-state-complete-status (QuestState): 0 not complete, 1 complete, 2 failed
        std::uint8_t taken;  // 0x8 quests.quest-state-taken (QuestState)
        std::uint8_t canBeGiven;  // 0x9 quests.quest-state-can-be-given (QuestState)
        std::byte unknownA[0x6];
        std::int64_t takeTime;  // 0x10 quests.quest-state-take-time (QuestState): game time

        QuestState() = delete;
        QuestState(const QuestState&) = delete;
        QuestState& operator=(const QuestState&) = delete;

        static QuestState* At(std::uintptr_t address) { return reinterpret_cast<QuestState*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // quests.quest-state-show-in-log (QuestState), at the running build's address
        bool ShowInLog() { return EngineTypes::FunctionAt<bool(__thiscall*)(QuestState*)>(EngineTypes::Address::QuestState_ShowInLog)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(QuestState, questId) == 0x0);
    static_assert(offsetof(QuestState, completeStatus) == 0x4);
    static_assert(offsetof(QuestState, taken) == 0x8);
    static_assert(offsetof(QuestState, canBeGiven) == 0x9);
    static_assert(offsetof(QuestState, takeTime) == 0x10);
}
