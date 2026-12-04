// truxx/game/uiWindows/TownDlg.h
//
// The game's TownDlg (its source file not named in hta.exe: placed by its family (?)), a ChildPanel.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ChildPanel.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct ConditionalClosingNode;
    struct String;

#pragma pack(push, 1)
    struct TownDlg : ChildPanel
    {
        std::byte unknown21C[0x38];
        ConditionalClosingNode* conditionalClosings;  // 0x254 town-dialog.conditional-closings (TownDlg): a std::list's head node: the towns whose leave asks the level's scripts

        TownDlg() = delete;
        TownDlg(const TownDlg&) = delete;
        TownDlg& operator=(const TownDlg&) = delete;

        static TownDlg* At(std::uintptr_t address) { return reinterpret_cast<TownDlg*>(address); }

        // town-dialog.add-conditional-closing (TownDlg), at the running build's address, ecx, eax the first 2, the rest on the stack: leaving that town asks first (Lua SetConditionalClosingForTown)
        static void AddConditionalClosing(TownDlg* dialog, const String* townName, const String* levelName) { EngineTypes::FunctionAt<void(__stdcall*)(TownDlg*, const String*, const String*)>(EngineTypes::Address::TownDlg_AddConditionalClosing)(dialog, townName, levelName); }
        // town-dialog.remove-conditional-closing (TownDlg), at the running build's address, __stdcall
        static void RemoveConditionalClosing(TownDlg* dialog, const String* townName, const String* levelName) { EngineTypes::FunctionAt<void(__stdcall*)(TownDlg*, const String*, const String*)>(EngineTypes::Address::TownDlg_RemoveConditionalClosing)(dialog, townName, levelName); }
    };
#pragma pack(pop)

    static_assert(offsetof(TownDlg, conditionalClosings) == 0x254);
}
