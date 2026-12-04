// truxx/game/uiWindows/MainWindows/InfoLine.h
//
// The game's InfoLine (its source file not named in hta.exe: placed by its family (?)).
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
    struct InfoLine
    {
        const char* text;  // 0x0 item-info.line-text (InfoLine): an engine string (its text first)
        std::byte unknown4[0x20];
        std::uint32_t id;  // 0x24 item-info.line-id (InfoLine): what the line tells ([item-info] line-id-...)

        InfoLine() = delete;
        InfoLine(const InfoLine&) = delete;
        InfoLine& operator=(const InfoLine&) = delete;

        static InfoLine* At(std::uintptr_t address) { return reinterpret_cast<InfoLine*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x28;  // item-info.line-size (InfoLine)
    };
#pragma pack(pop)

    static_assert(offsetof(InfoLine, text) == 0x0);
    static_assert(offsetof(InfoLine, id) == 0x24);
}
