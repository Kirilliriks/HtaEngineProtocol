// truxx/game/uiWindows/TownWindows/ConditionalClosing.h
//
// The game's ConditionalClosing (its source file not named in hta.exe: placed by its family (?)).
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
    struct ConditionalClosing
    {
        std::byte townName;  // 0x0 town-dialog.conditional-closing-town-name (ConditionalClosing): an engine string (take its address)
        std::byte unknown1[0xB];
        std::byte levelName;  // 0xC town-dialog.conditional-closing-level-name (ConditionalClosing): an engine string (take its address)

        ConditionalClosing() = delete;
        ConditionalClosing(const ConditionalClosing&) = delete;
        ConditionalClosing& operator=(const ConditionalClosing&) = delete;

        static ConditionalClosing* At(std::uintptr_t address) { return reinterpret_cast<ConditionalClosing*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ConditionalClosing, townName) == 0x0);
    static_assert(offsetof(ConditionalClosing, levelName) == 0xC);
}
