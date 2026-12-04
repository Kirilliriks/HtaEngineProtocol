// truxx/engine/ui/ImageWnd.h
//
// The game's ImageWnd (its source file not named in hta.exe: placed by its family (?)), a Wnd.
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
    struct ImageWnd : Wnd
    {

        ImageWnd() = delete;
        ImageWnd(const ImageWnd&) = delete;
        ImageWnd& operator=(const ImageWnd&) = delete;

        static ImageWnd* At(std::uintptr_t address) { return reinterpret_cast<ImageWnd*>(address); }
    };
#pragma pack(pop)

}
