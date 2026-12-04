// stringm3d.h
//
// The game's String (its source file not named in hta.exe: placed by its family (?)).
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
    struct String
    {
        const char* text;  // 0x0 string.text (String): the inline buffer for a short or empty text; null reads as empty
        std::uint32_t capacity;  // 0x4 string.capacity (String): the allocated text's size; 0: the text is the inline buffer
        std::byte inlineText[4];  // 0x8 string.inline-text (String): a short text's own buffer

        String() = delete;
        String(const String&) = delete;
        String& operator=(const String&) = delete;

        static String* At(std::uintptr_t address) { return reinterpret_cast<String*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // string.assign (String), at the running build's address: copies other's text; an empty one frees the text
        String* Assign(const String* other) { return EngineTypes::FunctionAt<String*(__thiscall*)(String*, const String*)>(EngineTypes::Address::String_Assign)(this, other); }
        // string.construct (String), at the running build's address: the constructor (null: empty)
        String* Construct(const char* value) { return EngineTypes::FunctionAt<String*(__thiscall*)(String*, const char*)>(EngineTypes::Address::String_Construct)(this, value); }
    };
#pragma pack(pop)

    static_assert(offsetof(String, text) == 0x0);
    static_assert(offsetof(String, capacity) == 0x4);
    static_assert(offsetof(String, inlineText) == 0x8);
}
