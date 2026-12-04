// core/ConsoleVariables.h
//
// The game's ConsoleVariables (its source file not named in hta.exe: placed by its family (?)).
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
    struct ConsoleVariables
    {

        ConsoleVariables() = delete;
        ConsoleVariables(const ConsoleVariables&) = delete;
        ConsoleVariables& operator=(const ConsoleVariables&) = delete;

        static ConsoleVariables* At(std::uintptr_t address) { return reinterpret_cast<ConsoleVariables*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t AiEnemiesRammingDamageCoeff = 0x26B8;  // memory.ai-enemies-ramming-damage-coeff (ConsoleVariables): a ConsoleVariable's offset in the table: ai_enemies_ramming_damage_coeff
        static constexpr std::uint32_t MusEnable = 0x1714;  // sound.music-enable-variable (ConsoleVariables): mus_Enable (a flag)
        static constexpr std::uint32_t MusVolume = 0x1740;  // sound.music-volume-variable (ConsoleVariables): mus_Volume
        static constexpr std::uint32_t SndEnable = 0x160C;  // sound.sound-enable-variable (ConsoleVariables): snd_Enable (a flag): speech and effects
        static constexpr std::uint32_t SpeechVolume = 0x1638;  // sound.speech-volume-variable (ConsoleVariables)
        static constexpr std::uint32_t EffectsVolume = 0x1664;  // sound.effects-volume-variable (ConsoleVariables)
    };
#pragma pack(pop)

}
