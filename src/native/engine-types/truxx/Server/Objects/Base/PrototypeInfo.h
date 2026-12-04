// truxx/Server/Objects/Base/PrototypeInfo.h
//
// The game's PrototypeInfo (hta.exe: truxx\Server\Objects\Base\PrototypeInfo.cpp).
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
    struct PrototypeInfo
    {
        std::byte unknown0[0x10];
        const char* name;  // 0x10 prototypes.name (PrototypeInfo): the prototype's name (a string object, its char* first)
        std::byte unknown14[0xC];
        std::int32_t resourceType;  // 0x20 prototypes.resource-type (PrototypeInfo): what a town's resource coefficients go by
        std::byte unknown24[0x4];
        std::int32_t price;  // 0x28 prototypes.price (PrototypeInfo): its Price
        std::uint8_t abstract;  // 0x2C prototypes.abstract (PrototypeInfo): 1: only a parent of others, nothing is made of it
        std::byte unknown2D[0x3];
        const char* parentName;  // 0x30 prototypes.parent-name (PrototypeInfo): ParentPrototype (a string object, its char* first; empty: none)
        std::byte unknown34[0x8];
        std::uintptr_t classDescriptor;  // 0x3C prototypes.class-descriptor (PrototypeInfo): the class registry's descriptor of the class its objects are made of

        PrototypeInfo() = delete;
        PrototypeInfo(const PrototypeInfo&) = delete;
        PrototypeInfo& operator=(const PrototypeInfo&) = delete;

        static PrototypeInfo* At(std::uintptr_t address) { return reinterpret_cast<PrototypeInfo*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x14, prototypes.function-get-price (PrototypeInfo)
        std::int32_t GetPrice() { return EngineTypes::Virtual<std::int32_t(__thiscall*)(PrototypeInfo*)>(this, 0x14)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(PrototypeInfo, name) == 0x10);
    static_assert(offsetof(PrototypeInfo, resourceType) == 0x20);
    static_assert(offsetof(PrototypeInfo, price) == 0x28);
    static_assert(offsetof(PrototypeInfo, abstract) == 0x2C);
    static_assert(offsetof(PrototypeInfo, parentName) == 0x30);
    static_assert(offsetof(PrototypeInfo, classDescriptor) == 0x3C);
}
