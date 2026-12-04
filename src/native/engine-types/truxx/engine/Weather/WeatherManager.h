// truxx/engine/Weather/WeatherManager.h
//
// The game's WeatherManager (its source file not named in hta.exe: placed by its family (?)).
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
#pragma pack(push, 1)
    struct WeatherManager
    {
        std::byte unknown0[0x4];
        std::byte* firstListBegin;  // 0x4 weather.first-list-begin (WeatherManager): Weather* entries, 4 bytes each: the list in use while listSelector is set
        std::byte* firstListEnd;  // 0x8 weather.first-list-end (WeatherManager)
        std::byte unknownC[0x8];
        std::byte* secondListBegin;  // 0x14 weather.second-list-begin (WeatherManager): the list in use while listSelector is clear
        std::byte* secondListEnd;  // 0x18 weather.second-list-end (WeatherManager)
        std::byte unknown1C[0x4];
        void* current;  // 0x20 weather.current (WeatherManager): the Weather in use, one of the list's entries
        std::byte unknown24[0x18];
        std::int32_t dayTime;  // 0x3C weather.day-time (WeatherManager): the part of the day, 0..3 (3 at night)
        float dayTimeStarts[4];  // 0x40 weather.day-time-start-0 (WeatherManager): the minute of the day each part starts
        std::uint8_t listSelector;  // 0x50 weather.list-selector (WeatherManager)

        WeatherManager() = delete;
        WeatherManager(const WeatherManager&) = delete;
        WeatherManager& operator=(const WeatherManager&) = delete;

        static WeatherManager* At(std::uintptr_t address) { return reinterpret_cast<WeatherManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // weather.set-weather (WeatherManager), at the running build's address
        void SetWeather(std::int32_t index) { EngineTypes::FunctionAt<void(__thiscall*)(WeatherManager*, std::int32_t)>(EngineTypes::Address::WeatherManager_SetWeather)(this, index); }
        // hooks.weather-apply (WeatherManager), at the running build's address: the part of the day picked, its light set; through EngineProtocol's patch, whose event comes as for the game's own
        void Apply() { EngineTypes::FunctionAt<void(__thiscall*)(WeatherManager*)>(EngineTypes::Address::WeatherManager_Apply)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(WeatherManager, firstListBegin) == 0x4);
    static_assert(offsetof(WeatherManager, firstListEnd) == 0x8);
    static_assert(offsetof(WeatherManager, secondListBegin) == 0x14);
    static_assert(offsetof(WeatherManager, secondListEnd) == 0x18);
    static_assert(offsetof(WeatherManager, current) == 0x20);
    static_assert(offsetof(WeatherManager, dayTime) == 0x3C);
    static_assert(offsetof(WeatherManager, dayTimeStarts) == 0x40);
    static_assert(offsetof(WeatherManager, listSelector) == 0x50);
}
