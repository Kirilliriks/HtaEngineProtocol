// truxx/Server/Objects/Base/CompositeObj.h
//
// The game's CompositeObj (hta.exe: truxx\Server\Objects\Base\CompositeObj.cpp), a Obj.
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
    struct CompositeObj : Obj
    {
        std::byte unknown78[0x4C];
        Obj** membersBegin;  // 0xC4 composite-obj.members-begin (CompositeObj): its first member
        Obj** membersEnd;  // 0xC8 composite-obj.members-end (CompositeObj)
        std::byte unknownCC[0xAD];
        std::uint8_t timerOn;  // 0x179 composite-obj.timer-on (CompositeObj)
        std::byte unknown17A[0x2];
        float timer;  // 0x17C composite-obj.timer (CompositeObj): seconds left
        std::uint8_t timerUnseen;  // 0x180 composite-obj.timer-unseen (CompositeObj): removed only on a frame its model was not drawn in

        CompositeObj() = delete;
        CompositeObj(const CompositeObj&) = delete;
        CompositeObj& operator=(const CompositeObj&) = delete;

        static CompositeObj* At(std::uintptr_t address) { return reinterpret_cast<CompositeObj*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(CompositeObj, membersBegin) == 0xC4);
    static_assert(offsetof(CompositeObj, membersEnd) == 0xC8);
    static_assert(offsetof(CompositeObj, timerOn) == 0x179);
    static_assert(offsetof(CompositeObj, timer) == 0x17C);
    static_assert(offsetof(CompositeObj, timerUnseen) == 0x180);
}
