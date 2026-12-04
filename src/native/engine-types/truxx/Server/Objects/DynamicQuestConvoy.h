// truxx/Server/Objects/DynamicQuestConvoy.h
//
// The game's DynamicQuestConvoy (its source file not named in hta.exe: placed by its family (?)), a DynamicQuest.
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
    struct DynamicQuestConvoy : DynamicQuest
    {
        std::byte unknownF4[0x1C];
        std::int32_t escortedId;  // 0x110 dynamic-quests.convoy-escorted (DynamicQuestConvoy): the escorted team

        DynamicQuestConvoy() = delete;
        DynamicQuestConvoy(const DynamicQuestConvoy&) = delete;
        DynamicQuestConvoy& operator=(const DynamicQuestConvoy&) = delete;

        static DynamicQuestConvoy* At(std::uintptr_t address) { return reinterpret_cast<DynamicQuestConvoy*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(DynamicQuestConvoy, escortedId) == 0x110);
}
