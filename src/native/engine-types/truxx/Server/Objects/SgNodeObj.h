// truxx/Server/Objects/SgNodeObj.h
//
// The game's SgNodeObj (hta.exe: truxx\Server\Objects\SgNodeObj.cpp), a Obj.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/Obj.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct SgNodeObj : Obj
    {
        std::byte unknown78[0x4C];
        const char* nodeName;  // 0xC4 sg-node-object.node-name (SgNodeObj): the scene-graph node it shows (a string object, its char* first)
        std::byte unknownC8[0x24];
        float scale;  // 0xEC sg-node-object.scale (SgNodeObj): 1: its own size

        SgNodeObj() = delete;
        SgNodeObj(const SgNodeObj&) = delete;
        SgNodeObj& operator=(const SgNodeObj&) = delete;

        static SgNodeObj* At(std::uintptr_t address) { return reinterpret_cast<SgNodeObj*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(SgNodeObj, nodeName) == 0xC4);
    static_assert(offsetof(SgNodeObj, scale) == 0xEC);
}
