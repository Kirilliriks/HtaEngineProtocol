// truxx/game/UiMisc/RepliesManager.h
//
// The game's RepliesManager (its source file not named in hta.exe: placed by its family (?)).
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
    struct ReplyNode;

#pragma pack(push, 1)
    struct RepliesManager
    {
        std::byte unknown0[0x38];
        ReplyNode* replies;  // 0x38 dialogs.replies-map-head (RepliesManager): every reply by name: its map's head node

        RepliesManager() = delete;
        RepliesManager(const RepliesManager&) = delete;
        RepliesManager& operator=(const RepliesManager&) = delete;

        static RepliesManager* At(std::uintptr_t address) { return reinterpret_cast<RepliesManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(RepliesManager, replies) == 0x38);
}
