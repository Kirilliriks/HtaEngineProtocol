// truxx/engine/ui/SliderWnd.h
//
// The game's SliderWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/Wnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct SliderWnd : Wnd
    {
        std::byte unknown21C[0xC];
        std::int32_t position;  // 0x228 options.slider-position (SliderWnd)

        SliderWnd() = delete;
        SliderWnd(const SliderWnd&) = delete;
        SliderWnd& operator=(const SliderWnd&) = delete;

        static SliderWnd* At(std::uintptr_t address) { return reinterpret_cast<SliderWnd*>(address); }

        // function table +0x120, options.slider-set-position-function (SliderWnd)
        void SetPosition(std::int32_t value) { EngineTypes::Virtual<void(__thiscall*)(SliderWnd*, std::int32_t)>(this, 0x120)(this, value); }
        // function table +0x124, options.slider-set-range-function (SliderWnd)
        void SetRange(std::int32_t minimum, std::int32_t maximum) { EngineTypes::Virtual<void(__thiscall*)(SliderWnd*, std::int32_t, std::int32_t)>(this, 0x124)(this, minimum, maximum); }
    };
#pragma pack(pop)

    static_assert(offsetof(SliderWnd, position) == 0x228);
}
