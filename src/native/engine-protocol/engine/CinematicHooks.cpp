// CinematicHooks.cpp

#include "engine/CinematicHooks.h"

#include "truxx/engine/impulses/ImpulseEvent.h"

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"
#include "truxx/engine/script/sArgStack.h"
#include "engine/UserInterface.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/engine/Cinematic.h"
#include "truxx/game/uiWindows/MiscWindows/CinemaPanel.h"
#include "truxx/game/CMiracle3d.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

#include <algorithm>
#include <array>
#include <utility>

namespace Engine
{
    namespace
    {
        // the skip handler: the impulse event in eax, the application in esi
        const CodePatcher::RegisterConvention SkipConvention{{CodePatcher::Register::Eax, CodePatcher::Register::Esi},
                                                             0};

        // the engine's lookup of a cinematic line: the map in ecx, the id's address in ebx, the result node in eax
        const CodePatcher::RegisterConvention FindLineConvention{
            {CodePatcher::Register::Ecx, CodePatcher::Register::Ebx, CodePatcher::Register::Eax}, 0};
        using FindLineFunction = void(__stdcall*)(std::uintptr_t map, const std::int32_t* lineId, std::uintptr_t* node);
        using FadeTimeFunction = float(__fastcall*)(std::uintptr_t camera, std::uintptr_t unused, std::int32_t phase);

        constexpr std::size_t ImpulseEventBytes = 16;  // as the game's own callers hold one ([game-impulse] impulse-event-...)
    }

    bool CinematicHooks::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.cinematicSkip, SkipConvention, reinterpret_cast<const void*>(&SkipHook),
                                    originalSkip, errorMessage) &&
               CodePatcher::Install(hooks.serverRaiseGameEvent, &RaiseGameEventHook, originalRaiseGameEvent,
                                    errorMessage) &&
               CodePatcher::Install(hooks.townStartEntryCinematic, &StartEntryCinematicHook,
                                    originalStartEntryCinematic, errorMessage) &&
               CodePatcher::Install(hooks.cinematicPlay, &PlayHook, originalPlay, errorMessage) &&
               CodePatcher::Install(hooks.cinematicFlyAround, &FlyAroundHook, originalFlyAround, errorMessage) &&
               CodePatcher::Install(hooks.cinematicWait, &WaitHook, originalWait, errorMessage);
    }

    bool CinematicHooks::InstallScriptCalls(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.cinematicPlay, &PlayHook, originalPlay, errorMessage) &&
               CodePatcher::Install(hooks.cinematicFlyAround, &FlyAroundHook, originalFlyAround, errorMessage) &&
               CodePatcher::Install(hooks.cinematicLuaStart, &LuaStartHook, originalLuaStart, errorMessage) &&
               CodePatcher::Install(hooks.luaUpdateCinematic, &LuaUpdateHook, originalLuaUpdate, errorMessage) &&
               CodePatcher::Install(hooks.luaChangeMode, &LuaChangeModeHook, originalLuaChangeMode, errorMessage) &&
               CodePatcher::Install(hooks.cinemaPanelAddMessage, &AddMessageHook, originalAddMessage, errorMessage);
    }

    bool CinematicHooks::RaiseScriptCall(EngineProtocolScriptCinematicEvent& event)
    {
        return !EventDispatcher::HasListeners(EngineProtocolEvent_ScriptCinematic) ||
               EventDispatcher::Dispatch(EngineProtocolEvent_ScriptCinematic, &event) != EngineProtocolEventResult_Block;
    }

    // The item the camera queues is a copy of its settings being set up, so they tell its fades and its wait.
    EngineProtocolScriptCinematicEvent CinematicHooks::DescribeItem(std::uintptr_t camera, float time)
    {
        const Protocol::Cinematic& data = Protocol::Get().cinematic;
        EngineProtocolScriptCinematicEvent event{EngineProtocolScriptCinematicKind_Item, time, 0.0f, 0.0f, 0, 0};
        if (data.fadeTime != 0)
        {
            const auto fadeTime = reinterpret_cast<FadeTimeFunction>(data.fadeTime);
            event.fadeInTime = fadeTime(camera, 0, 1);
            event.fadeOutTime = fadeTime(camera, 0, 3);
        }
        if (data.waitWhenStop != 0)
        {
            event.waitWhenStop = EngineMemory::Read<std::uint8_t>(camera + data.waitWhenStop) != 0 ? 1 : 0;
        }
        return event;
    }

    std::int32_t __fastcall CinematicHooks::LuaStartHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        EngineProtocolScriptCinematicEvent event{EngineProtocolScriptCinematicKind_Start, 0.0f, 0.0f, 0.0f, 0, 0};
        return RaiseScriptCall(event) ? originalLuaStart(arguments, unused) : 1;  // 1: as the method answers
    }

    std::int32_t __fastcall CinematicHooks::LuaUpdateHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        EngineProtocolScriptCinematicEvent event{EngineProtocolScriptCinematicKind_Update, 0.0f, 0.0f, 0.0f, 0, 0};
        return RaiseScriptCall(event) ? originalLuaUpdate(arguments, unused) : 1;
    }

    std::int32_t __fastcall CinematicHooks::LuaChangeModeHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        EngineProtocolScriptCinematicEvent event{EngineProtocolScriptCinematicKind_GameMode, 0.0f, 0.0f, 0.0f, 0, 0};
        return RaiseScriptCall(event) ? originalLuaChangeMode(arguments, unused) : 1;
    }

    // Its id and delay as the method reads them: GetInt(1), GetFloat(2) (a delay below 0 counts 0).
    std::int32_t __fastcall CinematicHooks::AddMessageHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        EngineProtocolScriptCinematicEvent event{EngineProtocolScriptCinematicKind_Line, 0.0f, 0.0f, 0.0f, 0, 0};
        hta::sArgStack& stack = *hta::sArgStack::At(arguments);
        event.lineId = stack.GetInt(1);
        event.time = std::max(stack.GetFloat(2), 0.0f);
        return RaiseScriptCall(event) ? originalAddMessage(arguments, unused) : 1;
    }

    bool CinematicHooks::GetLine(std::int32_t lineId, float& time, std::string& voice)
    {
        const Protocol& data = Protocol::Get();
        const Protocol::CinemaLines& lines = data.cinemaLines;
        if (lines.find == 0 || lines.nodeValue == 0)
        {
            Log::Write("cinematic lines: not available in this game build");
            return false;
        }
        const auto manager = UserInterface::GetManager();
        if (manager == 0)
        {
            return false;
        }
        const auto container = reinterpret_cast<std::uintptr_t>(hta::TruxxUiManager::At(manager)->GetCinemaLines());
        static const std::uintptr_t find = CodePatcher::MakeCaller(lines.find, FindLineConvention);
        if (container == 0 || find == 0)
        {
            return false;
        }
        // the panel's order: the first map, then the second
        for (const std::uint32_t mapOffset : {lines.firstMap, lines.secondMap})
        {
            const std::uintptr_t map = container + mapOffset;
            std::uintptr_t node = 0;
            reinterpret_cast<FindLineFunction>(find)(map, &lineId, &node);
            if (node == 0 || node == EngineMemory::Read<std::uintptr_t>(map + lines.mapHead))
            {
                continue;
            }
            const auto record = EngineMemory::Read<std::uintptr_t>(node + lines.nodeValue);
            if (record == 0)
            {
                continue;
            }
            const std::int32_t seconds = EngineMemory::Read<std::int32_t>(record + lines.recordTime);
            time = static_cast<float>(seconds == -1 ? lines.defaultTime : seconds);
            const auto voiceText = EngineMemory::Read<const char*>(record + lines.recordVoice);
            voice = voiceText != nullptr ? voiceText : "";
            return true;
        }
        return false;
    }

    bool CinematicHooks::SetLineSkip(bool enabled, std::string& errorMessage)
    {
        const Protocol::PatchedFunction& handler = Protocol::Get().cinematic.skipMessageImpulse;
        if (enabled)
        {
            return CodePatcher::Restore(handler, errorMessage);
        }
        // mov eax,1; ret: what the handler answers, without the panel's skip byte
        static constexpr std::array<std::byte, 6> Ignore{std::byte{0xB8}, std::byte{0x01}, std::byte{0x00},
                                                         std::byte{0x00}, std::byte{0x00}, std::byte{0xC3}};
        return CodePatcher::Replace(handler, Ignore, errorMessage);
    }

    void CinematicHooks::SetEndHeld(bool held)
    {
        endHeld = held;
        endHeldTold = false;
    }

    // The step ends a camera item only when this answers false, and asks again next frame otherwise. The
    // end of the item cannot be refused itself: the step runs on from it, on the phase it finds.
    bool __fastcall CinematicHooks::WaitHook(std::uintptr_t camera, std::uintptr_t unused)
    {
        if (originalWait(camera, unused))
        {
            return true;
        }
        if (!endHeld || townCinematic || hta::Cinematic::At(camera)->pathsQueued != 0)
        {
            return false;
        }
        // held from the last item's start; told once it would have ended
        if (!endHeldTold && IsItemOver(camera))
        {
            endHeldTold = true;
            if (EventDispatcher::HasListeners(EngineProtocolEvent_Cinematic))
            {
                EngineProtocolCinematicEvent cinematic{EngineProtocolCinematicStage_EndHeld, 0};
                EventDispatcher::Dispatch(EngineProtocolEvent_Cinematic, &cinematic);
            }
        }
        return true;
    }

    bool CinematicHooks::IsItemOver(std::uintptr_t cinematic)
    {
        hta::Cinematic& playing = *hta::Cinematic::At(cinematic);
        if (playing.GetItemTime(hta::Cinematic::ItemFadeOut) < std::max(playing.GetPathTimeLeft(), 0.0f))
        {
            return false;
        }
        const hta::CinemaPanel* const panel = hta::CinemaPanel::Find();
        return panel == nullptr || (panel->linesQueued == 0 && panel->lineShown == 0);
    }

    bool CinematicHooks::IsPlaying(std::uintptr_t application)
    {
        const hta::Cinematic* const cinematic = application != 0 ? hta::CMiracle3d::At(application)->cinematic : nullptr;
        return cinematic != nullptr && cinematic->playing != 0;
    }

    // The camera's playing field reads 0 between two paths and while an item whose time is up waits for the
    // cinema panel's lines ([cinematic] step): the game's own skip key skips then too.
    bool CinematicHooks::IsSkippable(std::uintptr_t application)
    {
        if (IsPlaying(application))
        {
            return true;
        }
        const Protocol& data = Protocol::Get();
        const auto cinematic =
            application != 0 ? reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::At(application)->cinematic) : 0;
        return cinematic != 0 && hta::CMiracle3d::At(application)->gameMode == data.application.cinematicGameMode &&
               hta::Cinematic::At(cinematic)->state < data.cinematic.endedState;
    }

    bool CinematicHooks::Skip(bool townCinematicToo)
    {
        const Protocol& data = Protocol::Get();
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        if (!IsSkippable(application) || (townCinematic && !townCinematicToo))
        {
            return false;
        }
        // the patched handler's original (no SkipAsked), else the engine's own handler
        static const std::uintptr_t caller =
            data.hooks.cinematicSkip.address != 0 ? CodePatcher::MakeCaller(data.hooks.cinematicSkip.address, SkipConvention)
                                                  : 0;
        const std::uintptr_t function = originalSkip != 0 ? originalSkip : caller;
        if (function == 0)
        {
            Log::Write("cinematic: no skip handler in this game build");
            return false;
        }
        static_assert(sizeof(hta::ImpulseEvent) <= ImpulseEventBytes);
        alignas(4) std::byte eventBytes[ImpulseEventBytes]{};
        hta::ImpulseEvent& event = *hta::ImpulseEvent::At(reinterpret_cast<std::uintptr_t>(eventBytes));
        event.impulse = static_cast<std::int32_t>(data.cinematic.skipImpulse);
        event.on = 1;
        reinterpret_cast<SkipFunction>(function)(event.Address(), application);
        Log::Write("cinematic: skipped{}", townCinematic ? " (a town's)" : "");
        return true;
    }

    // Only a press asks (the release does nothing in the engine either).
    std::int32_t __stdcall CinematicHooks::SkipHook(std::uintptr_t event, std::uintptr_t application)
    {
        if (hta::ImpulseEvent::At(event)->on != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_Cinematic))
        {
            EngineProtocolCinematicEvent cinematic{EngineProtocolCinematicStage_SkipAsked, townCinematic ? 1 : 0};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_Cinematic, &cinematic) == EngineProtocolEventResult_Block)
            {
                return 1;  // what the handler answers
            }
        }
        return reinterpret_cast<SkipFunction>(originalSkip)(event, application);
    }

    void __fastcall CinematicHooks::RaiseGameEventHook(std::uintptr_t server, std::uintptr_t unused, std::int32_t gameEvent)
    {
        originalRaiseGameEvent(server, unused, gameEvent);
        const Protocol::Cinematic& data = Protocol::Get().cinematic;
        if (gameEvent != data.skippedGameEvent && gameEvent != data.endedGameEvent)
        {
            return;
        }
        const bool town = townCinematic;
        townCinematic = false;
        if (EventDispatcher::HasListeners(EngineProtocolEvent_Cinematic))
        {
            EngineProtocolCinematicEvent cinematic{gameEvent == data.skippedGameEvent ? EngineProtocolCinematicStage_Skipped
                                                                                     : EngineProtocolCinematicStage_Ended,
                                                   town ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_Cinematic, &cinematic);
        }
    }

    // Started once a path plays that did not before (Play or FlyAround while one plays: the same cinematic).
    void CinematicHooks::TellStarted(std::uintptr_t camera, bool playedBefore)
    {
        if (!playedBefore && hta::Cinematic::At(camera)->playing != 0 &&
            EventDispatcher::HasListeners(EngineProtocolEvent_Cinematic))
        {
            EngineProtocolCinematicEvent cinematic{EngineProtocolCinematicStage_Started, townCinematic ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_Cinematic, &cinematic);
        }
    }

    void __fastcall CinematicHooks::PlayHook(std::uintptr_t camera, std::uintptr_t unused, float start, std::int32_t path)
    {
        if (EngineProtocolScriptCinematicEvent item = DescribeItem(camera, start); !RaiseScriptCall(item))
        {
            return;
        }
        const bool before = hta::Cinematic::At(camera)->playing != 0;
        originalPlay(camera, unused, start, path);
        TellStarted(camera, before);
    }

    // FlyAround sets the camera playing itself and does not go through Play.
    void __fastcall CinematicHooks::FlyAroundHook(std::uintptr_t camera, std::uintptr_t unused, float phi, float theta,
                                             float radius, float playTime, std::uintptr_t position,
                                             std::uintptr_t pathName)
    {
        if (EngineProtocolScriptCinematicEvent item = DescribeItem(camera, playTime); !RaiseScriptCall(item))
        {
            return;
        }
        const bool before = hta::Cinematic::At(camera)->playing != 0;
        originalFlyAround(camera, unused, phi, theta, radius, playTime, position, pathName);
        TellStarted(camera, before);
    }

    void __fastcall CinematicHooks::StartEntryCinematicHook(std::uintptr_t town, std::uintptr_t unused, std::uintptr_t vehicle,
                                                       std::uintptr_t path)
    {
        townCinematic = true;
        originalStartEntryCinematic(town, unused, vehicle, path);
    }
}
