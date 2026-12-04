// EngineMemory.h
//
// Plain reads and writes of the game's memory (this process): one load or store each. The
// objects module checks an object once through the engine's object table (EngineObject::Find)
// and then reads its fields directly, which is as fast as the engine's own code.
//
// The rule that keeps this safe: a view (EngineObject, EngineVehicle, ...) is valid until the
// game can delete objects. Take it inside one callback (a listener, a tick) and do not keep it
// after calling something that may delete objects (a Lua function such as Remove); keep an
// EngineObjectReference (the id) across those instead. Inside a hook, the object the engine
// passes is always valid.

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

class EngineMemory
{
public:
    EngineMemory() = delete;

    template <typename Value>
    static Value Read(std::uintptr_t address)
    {
        Value value;
        std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(Value));
        return value;
    }

    template <typename Value>
    static void Write(std::uintptr_t address, const Value& value)
    {
        std::memcpy(reinterpret_cast<void*>(address), &value, sizeof(Value));
    }

    // A zero-terminated text of at most maximumLength characters; empty for a null address.
    static std::string_view ReadText(std::uintptr_t address, std::size_t maximumLength)
    {
        if (address == 0)
        {
            return {};
        }
        const char* const text = reinterpret_cast<const char*>(address);
        return std::string_view(text, strnlen(text, maximumLength));
    }
};
