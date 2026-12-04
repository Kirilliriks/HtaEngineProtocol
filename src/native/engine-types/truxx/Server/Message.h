// truxx/Server/Message.h
//
// The game's Message (its source file not named in hta.exe: placed by its family (?)).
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
    struct Message
    {
        std::byte unknown0[0x8];
        std::int32_t objectId;  // 0x8 radio.message-object (Message): the object it is about (first-see: the one seen)

        Message() = delete;
        Message(const Message&) = delete;
        Message& operator=(const Message&) = delete;

        static Message* At(std::uintptr_t address) { return reinterpret_cast<Message*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // radio.message-sender (Message), at the running build's address: the sender's object id, by its kind
        std::int32_t GetSender() { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Message*)>(EngineTypes::Address::Message_GetSender)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Message, objectId) == 0x8);
}
