// WeatherManagerHooks.h
//
// The world's weather manager (hta.exe "engine\Weather\weatherManager.cpp"): the weathers of
// data\Weather.xml (clear, foggy, inclement, thunderstorm ...), one of them in use. A level
// starts with a random one; scripts change it (Lua SetWeather). A weather is its index in the
// manager's list, as SetWeather takes it: the same in every game with the same data files.
// The manager also keeps the part of the day the world shows (day-time 0 .. 3, 3 night), picked
// from the game time only when the weather is applied, or taken from a saved game when one is
// loaded. Apply and the save's load are patched (on demand) to raise WeatherAppliedEvent, apply
// also to keep a part of the day set by SetDayTime.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class WeatherManagerHooks
    {
    public:
        WeatherManagerHooks() = delete;

        // The index of the weather in use; -1 when there is none (no world, no weather).
        static int GetWeather();

        // How many weathers there are; 0 without a world.
        static int GetWeatherCount();

        // Puts the weather at this index in use and shows it, as Lua SetWeather does. False for
        // an index out of range or without a world.
        static bool SetWeather(int weather);

        // Shows the weather in use again for the game time now, as Lua UpdateWeather does: the
        // part of the day (day-time) is picked again and its light set. The engine does this only
        // when the world is set up, after leaving a town and when a script sets the weather, so a
        // game time set from outside needs it. False without a world.
        static bool Update();

        // The part of the day the world shows (0 .. 3, 3 night); -1 without a world.
        static int GetDayTime();

        // Keeps the part of the day at dayTime on every later apply whatever the game time says
        // (-1: picked from the game time again) and applies the weather now. False for a bad part
        // or when apply cannot be patched.
        static bool SetDayTime(int dayTime);

        // Patches apply (WeatherAppliedEvent, the kept part of the day) and the save's load
        // (WeatherAppliedEvent).
        static bool Install(std::string& errorMessage);

    private:
        // The world's weather manager; 0 when there is no world.
        static std::uintptr_t GetManager();

        // GetWeather / GetDayTime of this manager (-1 for manager 0).
        static int ReadWeather(std::uintptr_t manager);
        static int ReadDayTime(std::uintptr_t manager);

        // The begin and end of the weather list in use (Weather**).
        static std::uintptr_t GetListBegin(std::uintptr_t manager);
        static std::uintptr_t GetListEnd(std::uintptr_t manager);

        // void __thiscall Apply()
        using ApplyFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused);

        // void __thiscall LoadState(document, node), ret 0x8
        using LoadStateFunction = void(__fastcall*)(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t document,
                                                    std::uintptr_t node);

        static void __fastcall ApplyHook(std::uintptr_t manager, std::uintptr_t unused);
        static void __fastcall LoadStateHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t document,
                                             std::uintptr_t node);
        static void RaiseApplied(std::uintptr_t manager);

        static inline ApplyFunction originalApply = nullptr;
        static inline LoadStateFunction originalLoadState = nullptr;
        static inline int keptDayTime = -1;  // SetDayTime's (-1: none)
    };
}
