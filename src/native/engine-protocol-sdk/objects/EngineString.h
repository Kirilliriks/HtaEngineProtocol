// EngineString.h
//
// The engine's string (CStr) in the game's memory: 12 bytes, its text pointer first, then its length and a
// buffer of its own for a short text.

#pragma once

#include "objects/EngineMemory.h"

#include <cstdint>

// The engine's string as an argument of an engine function that only reads its text (it copies or compares it):
// the text pointer set, the rest zero. It points at the caller's text, which must stay while the call runs.
struct EngineStringArgument
{
    const char* text;
    std::uint32_t capacity = 0;  // 0: the text is no allocation of the engine's
    char inlineText[4]{};
};

class EngineString
{
public:
    EngineString() = delete;

    // The text of the engine's string at this address; "" for a null address or a string without a text. Never null.
    static const char* GetText(std::uintptr_t engineString)
    {
        const char* const text = engineString != 0 ? EngineMemory::Read<const char*>(engineString) : nullptr;
        return text != nullptr ? text : "";
    }
};
