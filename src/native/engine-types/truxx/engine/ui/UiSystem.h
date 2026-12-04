// truxx/engine/ui/UiSystem.h
//
// The game's UiSystem (its source file not named in hta.exe: placed by its family (?)).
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
    struct String;
    struct Wnd;

#pragma pack(push, 1)
    struct UiSystem
    {

        UiSystem() = delete;
        UiSystem(const UiSystem&) = delete;
        UiSystem& operator=(const UiSystem&) = delete;

        static UiSystem* At(std::uintptr_t address) { return reinterpret_cast<UiSystem*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // ui.play-sound (UiSystem), at the running build's address: looped null: the sound's own; -1: not played
        std::int32_t PlaySound(const String* name, const bool* looped) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(UiSystem*, const String*, const bool*)>(EngineTypes::Address::UiSystem_PlaySound)(this, name, looped); }
        // ui.is-window-alive (UiSystem), at the running build's address: the dispatcher's check of a message's sender and target (with -1)
        bool IsWindowAlive(Wnd* window, std::int32_t depth) { return EngineTypes::FunctionAt<bool(__thiscall*)(UiSystem*, Wnd*, std::int32_t)>(EngineTypes::Address::UiSystem_IsWindowAlive)(this, window, depth); }
        // ui.measure-text (UiSystem), at the running build's address: out: the width and height the text takes in the font (one line with wrap 0)
        float* MeasureText(float* out, const String* text, std::int32_t font, std::int32_t wrap, float width) { return EngineTypes::FunctionAt<float*(__thiscall*)(UiSystem*, float*, const String*, std::int32_t, std::int32_t, float)>(EngineTypes::Address::UiSystem_MeasureText)(this, out, text, font, wrap, width); }
        // ui.system-variable, the global at the running build's address
        static UiSystem*& Instance() { return EngineTypes::GlobalAt<UiSystem*>(EngineTypes::Address::UiSystem_Instance); }
    };
#pragma pack(pop)

}
