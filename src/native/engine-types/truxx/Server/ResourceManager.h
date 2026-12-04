// truxx/Server/ResourceManager.h
//
// The game's ResourceManager (hta.exe: truxx\Server\ResourceManager.cpp).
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
    struct ResourceManager
    {
        std::byte unknown0[0x10];
        std::uintptr_t* resourceTypesBegin;  // 0x10 prototypes.resource-types (ResourceManager): the ResourceType objects by id
        std::uintptr_t* resourceTypesEnd;  // 0x14 prototypes.resource-types-end (ResourceManager)

        ResourceManager() = delete;
        ResourceManager(const ResourceManager&) = delete;
        ResourceManager& operator=(const ResourceManager&) = delete;

        static ResourceManager* At(std::uintptr_t address) { return reinterpret_cast<ResourceManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t ResourceTypeName = 0x8;  // prototypes.resource-type-name (ResourceManager): ResourceType -> its Name (a string object, its char* first)

        // prototypes.resource-is-kind-of (ResourceManager), at the running build's address: the resource type is the ancestor or derives from it
        bool IsKindOf(std::int32_t type, std::int32_t ancestor) { return EngineTypes::FunctionAt<bool(__thiscall*)(ResourceManager*, std::int32_t, std::int32_t)>(EngineTypes::Address::ResourceManager_IsKindOf)(this, type, ancestor); }
        // prototypes.resource-manager-variable, the global at the running build's address
        static ResourceManager*& Instance() { return EngineTypes::GlobalAt<ResourceManager*>(EngineTypes::Address::ResourceManager_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(ResourceManager, resourceTypesBegin) == 0x10);
    static_assert(offsetof(ResourceManager, resourceTypesEnd) == 0x14);
}
