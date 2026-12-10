// truxx/Server/Objects/Gadget.h
//
// The game's Gadget (hta.exe: truxx\Server\Objects\Gadget.cpp), a Obj.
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
    struct Gadget : Obj
    {
        std::byte unknown78[0x48];
        std::int32_t slot;  // 0xC0 gadget.slot (Gadget): its slot of its vehicle's cabin, -1: none

        Gadget() = delete;
        Gadget(const Gadget&) = delete;
        Gadget& operator=(const Gadget&) = delete;

        static Gadget* At(std::uintptr_t address) { return reinterpret_cast<Gadget*>(address); }

        // gadget.apply-to-part (Gadget), at the running build's address: its change of one part of its vehicle put on (1) or taken off (0), as the vehicle's SetPart does for a part entering or leaving a slot
        void ApplyToPart(Obj* part, std::int32_t on) { EngineTypes::FunctionAt<void(__thiscall*)(Gadget*, Obj*, std::int32_t)>(EngineTypes::Address::Gadget_ApplyToPart)(this, part, on); }
    };
#pragma pack(pop)

    static_assert(offsetof(Gadget, slot) == 0xC0);
}
