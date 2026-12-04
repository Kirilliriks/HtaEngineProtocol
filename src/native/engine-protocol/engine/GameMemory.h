// GameMemory.h
//
// The engine's core object ([memory] in the engine data, hta::MemoryManager): its allocator, which owns the
// memory of most engine objects, std::map nodes and long string texts, and its console variables (the settings of
// data\config.cfg). What the engine allocated and hands over is freed here as the game frees it.

#pragma once

#include <cstdint>
#include <optional>

namespace Engine
{
    class GameMemory
    {
    public:
        GameMemory() = delete;

        // Memory the engine's allocator gave (a vector's buffer, a string's text); nothing for null.
        static void Free(const void* memory);
        // An engine string (hta::String) the engine wrote, e.g. a function's result: its text freed unless it is the
        // string's own short buffer. The string itself is the caller's.
        static void FreeString(const void* engineString);
        // A console variable's value, the entry at this offset of the console variables (hta::ConsoleVariables):
        // a float's, a flag's (its byte) or an int's, as a float; nullopt before the core exists.
        static std::optional<float> ReadConsoleVariable(std::uint32_t entry);
    };
}
