// truxx/Server/Objects/Base/AffixManager.h
//
// The game's AffixManager (its source file not named in hta.exe: placed by its family (?)).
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
    struct AffixManager
    {

        AffixManager() = delete;
        AffixManager(const AffixManager&) = delete;
        AffixManager& operator=(const AffixManager&) = delete;

        static AffixManager* At(std::uintptr_t address) { return reinterpret_cast<AffixManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // objects.get-affix (AffixManager), at the running build's address: null: none
        void* GetAffix(std::int32_t id) { return EngineTypes::FunctionAt<void*(__thiscall*)(AffixManager*, std::int32_t)>(EngineTypes::Address::AffixManager_GetAffix)(this, id); }
    };
#pragma pack(pop)

}
