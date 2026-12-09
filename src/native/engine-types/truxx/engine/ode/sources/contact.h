// truxx/engine/ode/sources/contact.h
//
// The game's dContact (its source file not named in hta.exe: placed by its family (?)).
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
    struct dContact
    {
        std::byte unknown0[0x2C];
        float position[3];  // 0x2C collisions.contact-position (dContact): the contact's point
        std::byte unknown38[0x4];
        float normal[3];  // 0x3C collisions.contact-normal (dContact): the contact's normal

        dContact() = delete;
        dContact(const dContact&) = delete;
        dContact& operator=(const dContact&) = delete;

        static dContact* At(std::uintptr_t address) { return reinterpret_cast<dContact*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x68;  // collisions.contact-size (dContact): a contact's bytes, as the near callback holds them
    };
#pragma pack(pop)

    static_assert(offsetof(dContact, position) == 0x2C);
    static_assert(offsetof(dContact, normal) == 0x3C);
}
