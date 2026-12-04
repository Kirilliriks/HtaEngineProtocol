// truxx/Server/Objects/Chest.h
//
// The game's Chest (hta.exe: truxx\Server\Objects\Chest.cpp), a SimplePhysicObj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/SimplePhysicObj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct Chest : SimplePhysicObj
    {
        std::byte unknown141[0x3];
        void* repository;  // 0x144 chest.repository (Chest): the GeomRepository of what it holds
        float lifeTime;  // 0x148 chest.life-time (Chest): seconds before it vanishes (saved as ChestLifeTime)

        Chest() = delete;
        Chest(const Chest&) = delete;
        Chest& operator=(const Chest&) = delete;

        static Chest* At(std::uintptr_t address) { return reinterpret_cast<Chest*>(address); }

        // chest.overflow-chest-prototype, the global at the running build's address: the first character of the prototype name of the box a full repository and the scripts' AddPlayerItemsWithBox make
        static const char& OverflowPrototypeName() { return EngineTypes::GlobalAt<const char>(EngineTypes::Address::Chest_OverflowPrototypeName); }
    };
#pragma pack(pop)

    static_assert(offsetof(Chest, repository) == 0x144);
    static_assert(offsetof(Chest, lifeTime) == 0x148);
}
