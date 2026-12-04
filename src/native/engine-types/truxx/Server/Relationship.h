// truxx/Server/Relationship.h
//
// The game's Relationship (hta.exe: truxx\Server\Relationship.cpp).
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
    struct Relationship
    {
        std::int32_t minimum;  // 0x0 relationship.minimum (Relationship): the smallest side (MinPlayerID)
        std::int32_t maximum;  // 0x4 relationship.maximum (Relationship): the largest side (MaxPlayerID)

        Relationship() = delete;
        Relationship(const Relationship&) = delete;
        Relationship& operator=(const Relationship&) = delete;

        static Relationship* At(std::uintptr_t address) { return reinterpret_cast<Relationship*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // town.get-relationship (Relationship), at the running build's address: the threshold the sides' tolerance reaches (enemy, neutral, ally)
        std::int32_t GetRelationship(std::int32_t belong1, std::int32_t belong2) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Relationship*, std::int32_t, std::int32_t)>(EngineTypes::Address::Relationship_GetRelationship)(this, belong1, belong2); }
        // relationship.get-tolerance (Relationship), at the running build's address: the current matrix's cell; a side to itself the own tolerance, outside the range 0
        float GetTolerance(std::int32_t belong1, std::int32_t belong2) { return EngineTypes::FunctionAt<float(__thiscall*)(Relationship*, std::int32_t, std::int32_t)>(EngineTypes::Address::Relationship_GetTolerance)(this, belong1, belong2); }
        // town.relationship-manager-variable, the global at the running build's address
        static Relationship*& Instance() { return EngineTypes::GlobalAt<Relationship*>(EngineTypes::Address::Relationship_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(Relationship, minimum) == 0x0);
    static_assert(offsetof(Relationship, maximum) == 0x4);
}
