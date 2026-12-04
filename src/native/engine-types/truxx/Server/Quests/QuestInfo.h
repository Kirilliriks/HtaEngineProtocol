// truxx/Server/Quests/QuestInfo.h
//
// The game's QuestInfo (its source file not named in hta.exe: placed by its family (?)).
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
    struct QuestInfo
    {
        std::byte unknown0[0x54];
        const char* name;  // 0x54 quests.quest-info-name (QuestInfo)

        QuestInfo() = delete;
        QuestInfo(const QuestInfo&) = delete;
        QuestInfo& operator=(const QuestInfo&) = delete;

        static QuestInfo* At(std::uintptr_t address) { return reinterpret_cast<QuestInfo*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(QuestInfo, name) == 0x54);
}
