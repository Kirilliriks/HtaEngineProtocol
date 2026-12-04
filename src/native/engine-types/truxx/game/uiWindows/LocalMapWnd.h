// truxx/game/uiWindows/LocalMapWnd.h
//
// The game's LocalMapWnd (its source file not named in hta.exe: placed by its family (?)), a ScreenWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ScreenWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct LocalMapWnd : ScreenWnd
    {

        LocalMapWnd() = delete;
        LocalMapWnd(const LocalMapWnd&) = delete;
        LocalMapWnd& operator=(const LocalMapWnd&) = delete;

        static LocalMapWnd* At(std::uintptr_t address) { return reinterpret_cast<LocalMapWnd*>(address); }

        // local-map.player-mark-init (LocalMapWnd), at the running build's address, esi the first 1, the rest on the stack: a new player mark window set up (bool in al)
        static std::int32_t InitPlayerMark(Wnd* mark) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(Wnd*)>(EngineTypes::Address::LocalMapWnd_InitPlayerMark)(mark); }
        // local-map.world-to-map (LocalMapWnd), at the running build's address, ecx, ebx the first 2, the rest on the stack: a world point's place on the map
        static float* WorldToMap(LocalMapWnd* map, void* view, float* out, const float* world) { return EngineTypes::FunctionAt<float*(__stdcall*)(LocalMapWnd*, void*, float*, const float*)>(EngineTypes::Address::LocalMapWnd_WorldToMap)(map, view, out, world); }
        // local-map.set-mark-position (LocalMapWnd), at the running build's address, eax, ecx the first 2, the rest on the stack
        static void SetMarkPosition(Wnd* mark, const float* centre) { EngineTypes::FunctionAt<void(__stdcall*)(Wnd*, const float*)>(EngineTypes::Address::LocalMapWnd_SetMarkPosition)(mark, centre); }
        // local-map.map-orientation (LocalMapWnd), at the running build's address, edi the first 1, the rest on the stack: the map's axes
        static float* GetOrientation(float* out, void* view) { return EngineTypes::FunctionAt<float*(__stdcall*)(float*, void*)>(EngineTypes::Address::LocalMapWnd_GetOrientation)(out, view); }
    };
#pragma pack(pop)

}
