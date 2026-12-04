// truxx/Server/Objects/DummyObject.h
//
// The game's DummyObject (hta.exe: truxx\Server\Objects\DummyObject.cpp), a SimplePhysicObj.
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
    struct DummyObject : SimplePhysicObj
    {
        std::byte unknown141[0x3];
        const char* modelName;  // 0x144 dummy-object.model-name (DummyObject): the model it shows (a string object, its char* first)

        DummyObject() = delete;
        DummyObject(const DummyObject&) = delete;
        DummyObject& operator=(const DummyObject&) = delete;

        static DummyObject* At(std::uintptr_t address) { return reinterpret_cast<DummyObject*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(DummyObject, modelName) == 0x144);
}
