// truxx/Server/Objects/Base/PrototypeManager.h
//
// The game's PrototypeManager (hta.exe: truxx\Server\Objects\Base\PrototypeManager.cpp).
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
    struct PrototypeInfo;

#pragma pack(push, 1)
    struct PrototypeManager
    {
        std::byte unknown0[0x28];
        PrototypeInfo** prototypesBegin;  // 0x28 prototypes.array-begin (PrototypeManager): the prototypes by id
        PrototypeInfo** prototypesEnd;  // 0x2C prototypes.array-end (PrototypeManager)

        PrototypeManager() = delete;
        PrototypeManager(const PrototypeManager&) = delete;
        PrototypeManager& operator=(const PrototypeManager&) = delete;

        static PrototypeManager* At(std::uintptr_t address) { return reinterpret_cast<PrototypeManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // prototypes.shown-name (PrototypeManager), at the running build's address: the prototype's name as the game shows it, into the engine string out (the caller frees its text); returns out
        void* GetShownName(void* out, std::int32_t prototypeId) { return EngineTypes::FunctionAt<void*(__thiscall*)(PrototypeManager*, void*, std::int32_t)>(EngineTypes::Address::PrototypeManager_GetShownName)(this, out, prototypeId); }
        // prototypes.manager-variable, the global at the running build's address
        static PrototypeManager*& Instance() { return EngineTypes::GlobalAt<PrototypeManager*>(EngineTypes::Address::PrototypeManager_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(PrototypeManager, prototypesBegin) == 0x28);
    static_assert(offsetof(PrototypeManager, prototypesEnd) == 0x2C);
}
