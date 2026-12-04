// truxx/game/TruxxUiManager.h
//
// The game's TruxxUiManager (hta.exe: truxx\game\TruxxUiManager.cpp).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct LevelInfoManager;
    struct NavPointManager;
    struct RepliesManager;
    struct String;
    struct Wnd;

#pragma pack(push, 1)
    struct TruxxUiManager
    {
        std::byte unknown0[0x4];
        std::byte gameUiManager;  // 0x4 ui.manager-base-offset (TruxxUiManager): its GameUiManager base, not at 0 (take its address)
        std::byte unknown5[0x193];
        const char* dynamicDialogsPath;  // 0x198 ui.manager-dynamic-dialogs-path (TruxxUiManager): the towns' jobs' dialogs file (a string object, its char* first)
        std::byte unknown19C[0x98];
        RepliesManager* repliesManager;  // 0x234 dialogs.replies-manager (TruxxUiManager)
        std::byte unknown238[0x4C];
        std::int32_t currentTown;  // 0x284 ui.manager-current-town (TruxxUiManager): the town windows' town, -1: none

        TruxxUiManager() = delete;
        TruxxUiManager(const TruxxUiManager&) = delete;
        TruxxUiManager& operator=(const TruxxUiManager&) = delete;

        static TruxxUiManager* At(std::uintptr_t address) { return reinterpret_cast<TruxxUiManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x40, ui.manager-add-window-function (TruxxUiManager): the window a counted reference by value: the function gives it back; 0: refused
        std::int32_t AddWindow(Wnd* window, std::int32_t* windowId, std::int32_t flag, std::int32_t show) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(TruxxUiManager*, Wnd*, std::int32_t*, std::int32_t, std::int32_t)>(this, 0x40)(this, window, windowId, flag, show); }
        // function table +0x50, ui.manager-set-visible-function (TruxxUiManager)
        std::int32_t SetVisible(std::int32_t windowId, std::int32_t visible, std::int32_t modal, std::int32_t modalShow, std::int32_t zero, std::int32_t* result) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(TruxxUiManager*, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t*)>(this, 0x50)(this, windowId, visible, modal, modalShow, zero, result); }
        // function table +0xC4, ui.manager-window-id-function (TruxxUiManager)
        std::int32_t GetWindowId(const String* windowName) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(TruxxUiManager*, const String*)>(this, 0xC4)(this, windowName); }
        // function table +0xC8, ui.manager-message-box-function (TruxxUiManager)
        std::int32_t MessageBox(const String* caption, const String* message, std::int32_t buttons, std::int32_t zero) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(TruxxUiManager*, const String*, const String*, std::int32_t, std::int32_t)>(this, 0xC8)(this, caption, message, buttons, zero); }
        // function table +0xA8, ui.manager-add-fading-message-by-id-function (TruxxUiManager): parameters: a std::vector<AIParam>
        void AddFadingMessageById(const String* textId, const void* parameters) { EngineTypes::Virtual<void(__thiscall*)(TruxxUiManager*, const String*, const void*)>(this, 0xA8)(this, textId, parameters); }
        // function table +0x8C, profiles.ui-manager-saves-manager-function (TruxxUiManager)
        void* GetSavesManager() { return EngineTypes::Virtual<void*(__thiscall*)(TruxxUiManager*)>(this, 0x8C)(this); }
        // function table +0x80, map-visibility.get-manager-function (TruxxUiManager): the levels' map visibility
        LevelInfoManager* GetLevelInfoManager() { return EngineTypes::Virtual<LevelInfoManager*(__thiscall*)(TruxxUiManager*)>(this, 0x80)(this); }
        // function table +0x90, cinema-lines.container-function (TruxxUiManager): the cinematic lines' records
        void* GetCinemaLines() { return EngineTypes::Virtual<void*(__thiscall*)(TruxxUiManager*)>(this, 0x90)(this); }
        // function table +0x84, nav-points.get-manager-function (TruxxUiManager): every level's nav points
        NavPointManager* GetNavPointManager() { return EngineTypes::Virtual<NavPointManager*(__thiscall*)(TruxxUiManager*)>(this, 0x84)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(TruxxUiManager, gameUiManager) == 0x4);
    static_assert(offsetof(TruxxUiManager, dynamicDialogsPath) == 0x198);
    static_assert(offsetof(TruxxUiManager, repliesManager) == 0x234);
    static_assert(offsetof(TruxxUiManager, currentTown) == 0x284);
}
