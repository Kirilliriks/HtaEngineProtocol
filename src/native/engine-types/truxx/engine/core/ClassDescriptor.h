// truxx/engine/core/ClassDescriptor.h
//
// The game's ClassDescriptor (its source file not named in hta.exe: placed by its family (?)).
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
    struct ClassDescriptor
    {
        const char* name;  // 0x0 classes.descriptor-name (ClassDescriptor): Gun, BulletLauncher, ...
        std::byte unknown4[0x8];
        const std::byte* parentFunction;  // 0xC classes.descriptor-parent-function (ClassDescriptor): its "get parent class" function: returns the parent's descriptor, a constant

        ClassDescriptor() = delete;
        ClassDescriptor(const ClassDescriptor&) = delete;
        ClassDescriptor& operator=(const ClassDescriptor&) = delete;

        static ClassDescriptor* At(std::uintptr_t address) { return reinterpret_cast<ClassDescriptor*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t GetClassFunction = 0x34;  // classes.get-class-function (ClassDescriptor): an object's function table: its "get class" function, which returns its class's descriptor, a constant
    };
#pragma pack(pop)

    static_assert(offsetof(ClassDescriptor, name) == 0x0);
    static_assert(offsetof(ClassDescriptor, parentFunction) == 0xC);
}
