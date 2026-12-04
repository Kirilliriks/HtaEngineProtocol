// truxx/engine/ui/CheckWnd.h
//
// The game's CheckWnd (its source file not named in hta.exe: placed by its family (?)), a ButtonWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/ButtonWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct CheckWnd : ButtonWnd
    {
        std::byte unknown21C[0x20];
        std::int32_t state;  // 0x23C options.check-state (CheckWnd): 0: unchecked

        CheckWnd() = delete;
        CheckWnd(const CheckWnd&) = delete;
        CheckWnd& operator=(const CheckWnd&) = delete;

        static CheckWnd* At(std::uintptr_t address) { return reinterpret_cast<CheckWnd*>(address); }

        // options.check-set-checked (CheckWnd), at the running build's address
        void SetChecked(std::int32_t checked) { EngineTypes::FunctionAt<void(__thiscall*)(CheckWnd*, std::int32_t)>(EngineTypes::Address::CheckWnd_SetChecked)(this, checked); }
    };
#pragma pack(pop)

    static_assert(offsetof(CheckWnd, state) == 0x23C);
}
