// truxx/game/uiWindows/NpcModelWnd.h
//
// The game's NpcModelWnd (its source file not named in hta.exe: placed by its family (?)), a ItemModelWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ItemModelWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct NpcModelWnd : ItemModelWnd
    {

        NpcModelWnd() = delete;
        NpcModelWnd(const NpcModelWnd&) = delete;
        NpcModelWnd& operator=(const NpcModelWnd&) = delete;

        static NpcModelWnd* At(std::uintptr_t address) { return reinterpret_cast<NpcModelWnd*>(address); }

        // model-window.npc-random-start (NpcModelWnd), at the running build's address, eax the first 1, the rest on the stack: its animation from a random point
        static void RandomStart(NpcModelWnd* window) { EngineTypes::FunctionAt<void(__stdcall*)(NpcModelWnd*)>(EngineTypes::Address::NpcModelWnd_RandomStart)(window); }
    };
#pragma pack(pop)

}
