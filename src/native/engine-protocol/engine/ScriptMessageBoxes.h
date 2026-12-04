// ScriptMessageBoxes.h
//
// The scripts' message boxes ("MsgManager.cpp"): Lua ShowMsgBox - dialoghelpers.lua
// SpawnMessageBox, the level's scripts' travel prompts ("8801": go to the next map?) and notices -
// shows a message of data\if\msgs by id as a modal dialog and gives the script its answer (the
// script waits; frames and level ticks go on meanwhile).
//
// Patched for the event: MsgManager::ShowMsgBox raises MessageBoxEvent before (a listener may
// block it: the box is not shown, the script gets the event's result) and after (the answer). It
// takes its manager in ecx and the message id in eax: patched with a CodePatcher::RegisterConvention.
// A trigger's script that can pause (ScriptThreads) raises the box's Before itself, at the Lua method call
// before it; the box then takes that call's outcome (SetRaised) and does not raise Before again.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <optional>
#include <string>

namespace Engine
{
    class ScriptMessageBoxes
    {
    public:
        ScriptMessageBoxes() = delete;

        static bool Install(std::string& errorMessage);  // MessageBoxEvent

        static constexpr std::int32_t NoAnswer = 2;  // the answer of a box that is not shown ("no")

        // ScriptThreads raised the next box's Before: with an answer the box is not shown and the script gets it;
        // without one the box shows (its After raised). ClearRaised after the method call, which may not reach it.
        static void SetRaised(std::optional<std::int32_t> answer);
        static void ClearRaised();

    private:
        // int ShowMsgBox(MsgManager* in ecx, int msgId in eax, bool pause), ret 4: as
        // __stdcall(manager, msgId, pause)
        using ShowFunction = std::int32_t(__stdcall*)(std::uintptr_t manager, std::int32_t messageId,
                                                      std::uint32_t pause);

        static std::int32_t __stdcall ShowHook(std::uintptr_t manager, std::int32_t messageId, std::uint32_t pause);

        static inline std::uintptr_t originalShow = 0;  // a ShowFunction
        static inline bool raised = false;
        static inline std::optional<std::int32_t> raisedAnswer;
    };
}
