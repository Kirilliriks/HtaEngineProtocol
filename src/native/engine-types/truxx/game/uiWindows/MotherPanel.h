// truxx/game/uiWindows/MotherPanel.h
//
// The game's MotherPanel (its source file not named in hta.exe: placed by its family (?)), a ModalWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/ModalWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct MotherPanel : ModalWnd
    {
        std::byte unknown21C[0x58];
        std::int32_t selectedPage;  // 0x274 inventory-ui.mother-panel-page (MotherPanel): the page selected

        MotherPanel() = delete;
        MotherPanel(const MotherPanel&) = delete;
        MotherPanel& operator=(const MotherPanel&) = delete;

        static MotherPanel* At(std::uintptr_t address) { return reinterpret_cast<MotherPanel*>(address); }

        // inventory-ui.mother-panel-close (MotherPanel), at the running build's address, __stdcall: Lua MotherPanel:LeaveTown's close: forced, the UI LeaveTown and the after-leave refresh too
        static void Close(MotherPanel* panel, std::int32_t force, std::int32_t quick) { EngineTypes::FunctionAt<void(__stdcall*)(MotherPanel*, std::int32_t, std::int32_t)>(EngineTypes::Address::MotherPanel_Close)(panel, force, quick); }
        // ui.mother-panel-show (MotherPanel), at the running build's address
        void Show() { EngineTypes::FunctionAt<void(__thiscall*)(MotherPanel*)>(EngineTypes::Address::MotherPanel_Show)(this); }
        // hooks.mother-panel-open-page (MotherPanel), at the running build's address, ecx, eax the first 2, the rest on the stack: through EngineProtocol's patch, which tells of the page
        static void OpenPage(MotherPanel* panel, std::int32_t page, std::int32_t show) { EngineTypes::FunctionAt<void(__stdcall*)(MotherPanel*, std::int32_t, std::int32_t)>(EngineTypes::Address::MotherPanel_OpenPage)(panel, page, show); }
        // hooks.mother-panel-show-town (MotherPanel), at the running build's address, eax the first 1, the rest on the stack: the town page; through EngineProtocol's patch
        static void ShowTown(MotherPanel* panel) { EngineTypes::FunctionAt<void(__stdcall*)(MotherPanel*)>(EngineTypes::Address::MotherPanel_ShowTown)(panel); }
    };
#pragma pack(pop)

    static_assert(offsetof(MotherPanel, selectedPage) == 0x274);
}
