// truxx/Server/Quests/QuestManager.h
//
// The game's QuestManager (its source file not named in hta.exe: placed by its family (?)).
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
    struct QuestInfo;

#pragma pack(push, 1)
    struct QuestManager
    {

        QuestManager() = delete;
        QuestManager(const QuestManager&) = delete;
        QuestManager& operator=(const QuestManager&) = delete;

        static QuestManager* At(std::uintptr_t address) { return reinterpret_cast<QuestManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0xC, quests.quest-manager-function-get-quest (QuestManager): null: none
        QuestInfo* GetQuest(std::int32_t id) { return EngineTypes::Virtual<QuestInfo*(__thiscall*)(QuestManager*, std::int32_t)>(this, 0xC)(this, id); }

        // quests.quest-manager-variable, the global at the running build's address
        static QuestManager*& Instance() { return EngineTypes::GlobalAt<QuestManager*>(EngineTypes::Address::QuestManager_Instance); }
    };
#pragma pack(pop)

}
