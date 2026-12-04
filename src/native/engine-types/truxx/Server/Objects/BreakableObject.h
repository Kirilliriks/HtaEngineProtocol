// truxx/Server/Objects/BreakableObject.h
//
// The game's BreakableObject (hta.exe: truxx\Server\Objects\BreakableObject.cpp), a SimplePhysicObj.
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
    struct BreakableObject : SimplePhysicObj
    {
        std::byte unknown141[0x3];
        std::int32_t destroyable;  // 0x144 breakable-object.destroyable (BreakableObject): its prototype's Destroyable
        std::byte unknown148[0x4];
        std::int32_t state;  // 0x14C breakable-object.state (BreakableObject): 0 standing, 1 knocked loose, 2 destroyed

        BreakableObject() = delete;
        BreakableObject(const BreakableObject&) = delete;
        BreakableObject& operator=(const BreakableObject&) = delete;

        static BreakableObject* At(std::uintptr_t address) { return reinterpret_cast<BreakableObject*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(BreakableObject, destroyable) == 0x144);
    static_assert(offsetof(BreakableObject, state) == 0x14C);
}
