// TeamHooks.h
//
// The engine's team. A team's AI is a decision matrix (data\gamedata\lua\teammain.lua and its
// sub-matrices, built into a C++ matrix once by data\scripts\aireader.lua). Every frame the
// team's update ([team] think) steps it once: signals ("attack", "move") switch its state, and the
// state's function runs (TeamAIOnStartAttack picks a tactic and gives the vehicles targets,
// TeamAIOnMoveAlongPath gives them destinations, ...). The step is patched to raise
// TeamDecisionStepEvent; a listener may skip it (the team then stays in its state, its
// bookkeeping - members, removal when empty - still runs).

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class TeamHooks
    {
    public:
        TeamHooks() = delete;

        static bool Install(std::string& errorMessage);

#ifdef ENGINE_PROTOCOL_DEBUG
        // The team (object id) whose AI step runs on this thread, or -1.
        static int GetRunningTeamObjectId() { return runningTeamObjectId; }
#endif

    private:
        // void __thiscall Step(Team* team), ret 0x4; ecx = the team's matrix state
        static void __fastcall DecisionStep(std::uintptr_t decisions, std::uintptr_t unused, std::uintptr_t team);

        using DecisionStepFunction = void(__fastcall*)(std::uintptr_t decisions, std::uintptr_t unused,
                                                       std::uintptr_t team);
        static inline DecisionStepFunction originalDecisionStep = nullptr;
#ifdef ENGINE_PROTOCOL_DEBUG
        static inline thread_local int runningTeamObjectId = -1;
#endif
    };
}
