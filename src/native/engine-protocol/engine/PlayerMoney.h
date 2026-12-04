// PlayerMoney.h
//
// The player's money (the Player's money field, Lua g_Player:GetMoney): every change goes through
// its AddMoney - Lua g_Player:AddMoney (the dialogs' and quests' rewards and payments,
// dialoghelpers.lua AddPlayerMoney) and the shops' and workshops' deals.
//
// Patched for the events: AddMoney raises PlayerMoneyChangeEvent before (a listener may block it)
// and after; a money window's (PlayerMoneyWnd) refresh, which writes the money into its value box,
// raises MoneyWindowRefreshedEvent after it. The refresh takes its window in eax: it is patched with
// a CodePatcher::RegisterConvention, so its replacement is __stdcall.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class PlayerMoney
    {
    public:
        PlayerMoney() = delete;

        static bool Install(std::string& errorMessage);         // PlayerMoneyChangeEvent
        static bool InstallWindows(std::string& errorMessage);  // MoneyWindowRefreshedEvent

    private:
        // void __thiscall AddMoney(int amount), ret 0x4
        using AddMoneyFunction = void(__fastcall*)(std::uintptr_t player, std::uintptr_t unused, std::int32_t amount);

        // void Refresh(PlayerMoneyWnd* in eax): as __stdcall(window)
        using RefreshWindowFunction = void(__stdcall*)(std::uintptr_t window);

        static void __fastcall AddMoneyHook(std::uintptr_t player, std::uintptr_t unused, std::int32_t amount);
        static void __stdcall RefreshWindowHook(std::uintptr_t window);

        static inline AddMoneyFunction originalAddMoney = nullptr;
        static inline std::uintptr_t originalRefreshWindow = 0;  // a RefreshWindowFunction
    };
}
