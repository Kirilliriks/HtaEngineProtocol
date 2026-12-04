// truxx/Server/Objects/DynamicQuest.h
//
// The game's DynamicQuest (its source file not named in hta.exe: placed by its family (?)), a Obj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Obj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct DynamicQuest : Obj
    {
        std::byte unknown78[0x48];
        std::int32_t reward;  // 0xC0 dynamic-quests.reward (DynamicQuest): money (GetReward)
        std::byte unknownC4[0x20];
        std::uint8_t rewardLine;  // 0xE4 dynamic-quests.reward-line (DynamicQuest): done: it shows its money line
        std::byte unknownE5[0x3];
        std::int32_t status;  // 0xE8 dynamic-quests.status (DynamicQuest): 0 not taken, 1 taken, 2 done, 3 failed, 4 removed
        std::int32_t hirer;  // 0xEC dynamic-quests.hirer (DynamicQuest): the id of the town that gives it
        std::int32_t target;  // 0xF0 dynamic-quests.target (DynamicQuest): the id of what it is about (a town to reach, a vehicle to destroy, ...)

        DynamicQuest() = delete;
        DynamicQuest(const DynamicQuest&) = delete;
        DynamicQuest& operator=(const DynamicQuest&) = delete;

        static DynamicQuest* At(std::uintptr_t address) { return reinterpret_cast<DynamicQuest*>(address); }

        // function table +0x128, dynamic-quests.fail-function (DynamicQuest): while taken: its failure message and status 3
        void Fail() { EngineTypes::Virtual<void(__thiscall*)(DynamicQuest*)>(this, 0x128)(this); }

        // hooks.dynamic-quest-create (DynamicQuest), at the running build's address, ecx, edx the first 2, the rest on the stack: a town's job of the type; through EngineProtocol's patch, whose events come as for the game's own
        static DynamicQuest* Create(std::int32_t questType, std::int32_t targetId, std::int32_t hirerId) { return EngineTypes::FunctionAt<DynamicQuest*(__stdcall*)(std::int32_t, std::int32_t, std::int32_t)>(EngineTypes::Address::DynamicQuest_Create)(questType, targetId, hirerId); }
    };
#pragma pack(pop)

    static_assert(offsetof(DynamicQuest, reward) == 0xC0);
    static_assert(offsetof(DynamicQuest, rewardLine) == 0xE4);
    static_assert(offsetof(DynamicQuest, status) == 0xE8);
    static_assert(offsetof(DynamicQuest, hirer) == 0xEC);
    static_assert(offsetof(DynamicQuest, target) == 0xF0);
}
