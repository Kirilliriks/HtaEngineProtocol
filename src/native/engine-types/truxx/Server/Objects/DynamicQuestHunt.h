// truxx/Server/Objects/DynamicQuestHunt.h
//
// The game's DynamicQuestHunt (its source file not named in hta.exe: placed by its family (?)), a DynamicQuest.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/DynamicQuest.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct DynamicQuestHunt : DynamicQuest
    {
        std::byte unknownF4[0x20];
        float huntTime;  // 0x114 dynamic-quests.hunt-time (DynamicQuestHunt): seconds since it was taken

        DynamicQuestHunt() = delete;
        DynamicQuestHunt(const DynamicQuestHunt&) = delete;
        DynamicQuestHunt& operator=(const DynamicQuestHunt&) = delete;

        static DynamicQuestHunt* At(std::uintptr_t address) { return reinterpret_cast<DynamicQuestHunt*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(DynamicQuestHunt, huntTime) == 0x114);
}
