// truxx/game/uiWindows/ElectronicDigitalWnd.h
//
// The game's ElectronicDigitalWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/Wnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct ElectronicDigitalWnd : Wnd
    {

        ElectronicDigitalWnd() = delete;
        ElectronicDigitalWnd(const ElectronicDigitalWnd&) = delete;
        ElectronicDigitalWnd& operator=(const ElectronicDigitalWnd&) = delete;

        static ElectronicDigitalWnd* At(std::uintptr_t address) { return reinterpret_cast<ElectronicDigitalWnd*>(address); }

        // digital-window.create-from-pattern (ElectronicDigitalWnd), at the running build's address, eax the first 1, the rest on the stack: 0: not made (the pattern has no parent)
        static std::int32_t CreateFromPattern(ElectronicDigitalWnd* window, Wnd* pattern, std::int32_t deletePattern) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(ElectronicDigitalWnd*, Wnd*, std::int32_t)>(EngineTypes::Address::ElectronicDigitalWnd_CreateFromPattern)(window, pattern, deletePattern); }
        // digital-window.set-symbol-size (ElectronicDigitalWnd), at the running build's address, eax, edi the first 2, the rest on the stack: size 1: the large symbols
        static void SetSymbolSize(std::int32_t size, ElectronicDigitalWnd* window) { EngineTypes::FunctionAt<void(__stdcall*)(std::int32_t, ElectronicDigitalWnd*)>(EngineTypes::Address::ElectronicDigitalWnd_SetSymbolSize)(size, window); }
        // digital-window.set-number (ElectronicDigitalWnd), at the running build's address, eax the first 1, the rest on the stack: bool in al
        static std::int32_t SetNumber(std::int32_t number, ElectronicDigitalWnd* window, std::int32_t append, std::int32_t width, std::int32_t leadingZeros) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(std::int32_t, ElectronicDigitalWnd*, std::int32_t, std::int32_t, std::int32_t)>(EngineTypes::Address::ElectronicDigitalWnd_SetNumber)(number, window, append, width, leadingZeros); }
        // digital-window.clear (ElectronicDigitalWnd), at the running build's address, edi the first 1, the rest on the stack
        static void Clear(ElectronicDigitalWnd* window) { EngineTypes::FunctionAt<void(__stdcall*)(ElectronicDigitalWnd*)>(EngineTypes::Address::ElectronicDigitalWnd_Clear)(window); }
        // digital-window.set-color (ElectronicDigitalWnd), at the running build's address, eax, esi the first 2, the rest on the stack
        static void SetColor(std::uint32_t argb, ElectronicDigitalWnd* window) { EngineTypes::FunctionAt<void(__stdcall*)(std::uint32_t, ElectronicDigitalWnd*)>(EngineTypes::Address::ElectronicDigitalWnd_SetColor)(argb, window); }
    };
#pragma pack(pop)

}
