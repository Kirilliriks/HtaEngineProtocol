// WeatherManagerHooks.cpp

#include "engine/WeatherManagerHooks.h"
#include "truxx/Server/server.h"

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"
#include "truxx/engine/Weather/WeatherManager.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

#include <array>

namespace Engine
{
    int WeatherManagerHooks::GetWeather()
    {
        return ReadWeather(GetManager());
    }

    int WeatherManagerHooks::ReadWeather(std::uintptr_t manager)
    {
        if (manager == 0)
        {
            return -1;
        }
        const auto current = reinterpret_cast<std::uintptr_t>(hta::WeatherManager::At(manager)->current);
        const std::uintptr_t begin = GetListBegin(manager);
        const std::uintptr_t end = GetListEnd(manager);
        for (std::uintptr_t entry = begin; current != 0 && entry != 0 && entry < end; entry += sizeof(std::uint32_t))
        {
            if (EngineMemory::Read<std::uintptr_t>(entry) == current)
            {
                return static_cast<int>((entry - begin) / sizeof(std::uint32_t));
            }
        }
        return -1;
    }

    int WeatherManagerHooks::GetWeatherCount()
    {
        const std::uintptr_t manager = GetManager();
        const std::uintptr_t begin = manager != 0 ? GetListBegin(manager) : 0;
        return begin != 0 ? static_cast<int>((GetListEnd(manager) - begin) / sizeof(std::uint32_t)) : 0;
    }

    bool WeatherManagerHooks::SetWeather(int weather)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || weather < 0 || weather >= GetWeatherCount())
        {
            return false;
        }
        hta::WeatherManager::At(manager)->SetWeather(weather);
        hta::WeatherManager::At(manager)->Apply();
        return true;
    }

    bool WeatherManagerHooks::Update()
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || GetWeatherCount() == 0)
        {
            return false;  // apply returns at once without weathers too
        }
        hta::WeatherManager::At(manager)->Apply();
        return true;
    }

    int WeatherManagerHooks::GetDayTime()
    {
        return ReadDayTime(GetManager());
    }

    int WeatherManagerHooks::ReadDayTime(std::uintptr_t manager)
    {
        return manager != 0 && GetListBegin(manager) != 0
                   ? hta::WeatherManager::At(manager)->dayTime
                   : -1;
    }

    bool WeatherManagerHooks::SetDayTime(int dayTime)
    {
        if (dayTime < -1 || dayTime > 3)
        {
            return false;
        }
        if (dayTime >= 0 && originalApply == nullptr)
        {
            std::string errorMessage;
            if (!Install(errorMessage))
            {
                Log::Write("the part of the day can NOT be kept: {}", errorMessage);
                return false;
            }
        }
        keptDayTime = dayTime;
        Update();
        return true;
    }

    bool WeatherManagerHooks::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return (originalApply != nullptr ||
                CodePatcher::Install(hooks.weatherApply, &ApplyHook, originalApply, errorMessage)) &&
               (originalLoadState != nullptr ||
                CodePatcher::Install(hooks.weatherLoadState, &LoadStateHook, originalLoadState, errorMessage));
    }

    // Apply picks the part of the day from the minute of the day m: 0 when start0 <= m < start1, 1
    // up to start2, 2 up to start3, else 3. To keep a part the four starts are set so any minute
    // falls into it, and put back after the call.
    void __fastcall WeatherManagerHooks::ApplyHook(std::uintptr_t manager, std::uintptr_t unused)
    {
        float* const starts = hta::WeatherManager::At(manager)->dayTimeStarts;
        if (keptDayTime >= 0)  // also a new level's world, before the server points at it
        {
            static constexpr float Far = 1.0e9f;
            static constexpr std::array<std::array<float, 4>, 4> KeptStarts{{
                {-Far, Far, 2.0f * Far, 3.0f * Far},
                {-2.0f * Far, -Far, Far, 2.0f * Far},
                {-3.0f * Far, -2.0f * Far, -Far, Far},
                {Far, Far, Far, Far},
            }};
            std::array<float, 4> ownStarts{};
            for (std::size_t index = 0; index < ownStarts.size(); ++index)
            {
                ownStarts[index] = starts[index];
                starts[index] = KeptStarts[keptDayTime][index];
            }
            originalApply(manager, unused);
            for (std::size_t index = 0; index < ownStarts.size(); ++index)
            {
                starts[index] = ownStarts[index];
            }
        }
        else
        {
            originalApply(manager, unused);
        }
        RaiseApplied(manager);
    }

    // A saved game's weather and part of the day, put in use without apply (the set-up applied a
    // random weather before): what the world shows from now on.
    void __fastcall WeatherManagerHooks::LoadStateHook(std::uintptr_t manager, std::uintptr_t unused, std::uintptr_t document,
                                                  std::uintptr_t node)
    {
        originalLoadState(manager, unused, document, node);
        if (keptDayTime >= 0 && originalApply != nullptr)
        {
            ApplyHook(manager, unused);  // the kept part instead of the save's (raises the event)
            return;
        }
        RaiseApplied(manager);
    }

    void WeatherManagerHooks::RaiseApplied(std::uintptr_t manager)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_WeatherApplied))
        {
            EngineProtocolWeatherAppliedEvent event{ReadWeather(manager), ReadDayTime(manager)};
            EventDispatcher::Dispatch(EngineProtocolEvent_WeatherApplied, &event);
        }
    }

    std::uintptr_t WeatherManagerHooks::GetManager()
    {
        const Protocol& data = Protocol::Get();
        const hta::Server* const server = hta::Server::Instance();
        const auto world = server != nullptr ? reinterpret_cast<std::uintptr_t>(server->world) : 0;
        return world != 0 ? world + data.weather.managerOffset : 0;
    }

    std::uintptr_t WeatherManagerHooks::GetListBegin(std::uintptr_t manager)
    {
        const hta::WeatherManager& weather = *hta::WeatherManager::At(manager);
        return reinterpret_cast<std::uintptr_t>(weather.listSelector != 0 ? weather.firstListBegin : weather.secondListBegin);
    }

    std::uintptr_t WeatherManagerHooks::GetListEnd(std::uintptr_t manager)
    {
        const hta::WeatherManager& weather = *hta::WeatherManager::At(manager);
        return reinterpret_cast<std::uintptr_t>(weather.listSelector != 0 ? weather.firstListEnd : weather.secondListEnd);
    }
}
