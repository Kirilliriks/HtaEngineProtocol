// ScriptThreads.cpp

#include "engine/ScriptThreads.h"

#include "engine/ScriptMessageBoxes.h"
#include "engine/ServerHooks.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "lua/GameLua.h"
#include "memory/CodePatcher.h"
#include "objects/EngineTrigger.h"
#ifdef ENGINE_PROTOCOL_DEBUG
#include "engine/debug/MethodCallCheck.h"
#endif

#include <cstring>
#include <utility>
#include <vector>

namespace Engine
{
    namespace
    {
        // the registry's table of the script threads (by script number), which keeps them from the collector
        constexpr char ThreadsKey[] = "EngineProtocol.ScriptThreads";
        // a game object method call's stack: the method (light userdata), the object, then its arguments
        constexpr int MethodIndex = 1;
        constexpr int MessageIdIndex = 3;
        constexpr int PauseIndex = 4;

        using NewThreadFunction = lua_State*(__fastcall*)(lua_State* luaState);
        using MoveFunction = void(__fastcall*)(lua_State* from, lua_State* to, int count);
        using ResumeFunction = int(__fastcall*)(lua_State* luaState, int argumentCount);
        using YieldFunction = int(__fastcall*)(lua_State* luaState, int resultCount);

        lua_State** GetStateVariable()
        {
            return reinterpret_cast<lua_State**>(Protocol::Get().lua.stateVariable);
        }

        void Move(lua_State* from, lua_State* to, int count)
        {
            reinterpret_cast<MoveFunction>(Protocol::Get().luaThreads.move)(from, to, count);
        }

        // registry[ThreadsKey] pushed, made at its first use
        void PushThreadTable(lua_State* luaState)
        {
            GameLua::PushLengthString(luaState, ThreadsKey, std::strlen(ThreadsKey));
            GameLua::GetTable(luaState, GameLua::RegistryIndex);
            if (GameLua::Type(luaState, -1) == static_cast<int>(GameLua::ValueType::Table))
            {
                return;
            }
            GameLua::SetTop(luaState, -2);
            GameLua::NewTable(luaState);
            GameLua::PushLengthString(luaState, ThreadsKey, std::strlen(ThreadsKey));
            GameLua::PushValue(luaState, -2);
            GameLua::SetTable(luaState, GameLua::RegistryIndex);
        }

        // a new thread, kept in the threads' table under the script's number
        lua_State* NewThread(lua_State* luaState, std::int32_t script)
        {
            PushThreadTable(luaState);
            lua_State* const thread = reinterpret_cast<NewThreadFunction>(Protocol::Get().luaThreads.newThread)(luaState);
            GameLua::RawSetInteger(luaState, -2, script);
            GameLua::SetTop(luaState, -2);
            return thread;
        }

        // the thread let go: the collector takes it
        void ReleaseThread(std::int32_t script)
        {
            lua_State* const luaState = *GetStateVariable();
            if (luaState == nullptr)
            {
                return;
            }
            PushThreadTable(luaState);
            GameLua::PushNil(luaState);
            GameLua::RawSetInteger(luaState, -2, script);
            GameLua::SetTop(luaState, -2);
        }

        const char* GetTriggerName(std::uintptr_t trigger)
        {
            const auto name = hta::Obj::At(trigger)->name;
            return name != nullptr ? name : "";
        }
    }

    bool ScriptThreads::SetEnabled(bool enable, std::string& errorMessage)
    {
        if (!enable)
        {
            DropAll();
            enabled = false;
            return true;
        }
        const Protocol& data = Protocol::Get();
        const Protocol::LuaThreads& threads = data.luaThreads;
        if (threads.newThread == 0 || threads.move == 0 || threads.resume == 0 || threads.yield == 0 ||
            threads.stateCallInfo == 0 || threads.showMessageBox == 0 || data.hooks.scriptProtectedCallCall.address == 0)
        {
            errorMessage = "this game build's engine data has no Lua threads or no script runner's call";
            return false;
        }
        if (originalProtectedCall == nullptr &&
            !CodePatcher::InstallCall(data.hooks.scriptProtectedCallCall, &ProtectedCallHook, originalProtectedCall,
                                      errorMessage))
        {
            return false;
        }
        // Server::Init's patch drops the paused scripts at a level's load
        if (!InstallMethodCall(errorMessage) || !ScriptMessageBoxes::Install(errorMessage) ||
            !ServerHooks::Install(errorMessage))
        {
            return false;
        }
        enabled = true;
        Log::Write("script threads: a trigger's script can pause at a message box");
        return true;
    }

    bool ScriptThreads::InstallMethodCall(std::string& errorMessage)
    {
        return originalCallMethod != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.objectMethodCall, &CallMethodHook, originalCallMethod,
                                    errorMessage);
    }

    void ScriptThreads::BeginTriggerRun(std::uintptr_t trigger)
    {
        pendingTrigger = trigger;
        pausedByRun = 0;
    }

    std::int32_t ScriptThreads::EndTriggerRun()
    {
        pendingTrigger = 0;
        return std::exchange(pausedByRun, 0);
    }

    // The runner's lua_pcall: a trigger's script (BeginTriggerRun named it) on a thread of its own; any other call
    // goes to lua_pcall. The function and its arguments are on the game's state (the runner pushed them there); what
    // stays on it afterwards is what lua_pcall leaves: nothing (a trigger's script wants no results) or the error.
    int __fastcall ScriptThreads::ProtectedCallHook(lua_State* luaState, int argumentCount, int resultCount, int errorHandler)
    {
        const std::uintptr_t trigger = std::exchange(pendingTrigger, 0);
        if (trigger == 0 || !enabled || runningThread != nullptr || resultCount != 0 || errorHandler != 0)
        {
            return originalProtectedCall(luaState, argumentCount, resultCount, errorHandler);
        }
        const std::int32_t script = nextScript++;
        lua_State* const thread = NewThread(luaState, script);
        if (thread == nullptr)
        {
            return originalProtectedCall(luaState, argumentCount, resultCount, errorHandler);
        }
        Move(luaState, thread, argumentCount + 1);
        bool pausedHere = false;
        const int status = Run(thread, argumentCount, pausedHere);
        if (pausedHere)
        {
            paused[script] = {thread, trigger, EngineObject::At<EngineTrigger>(trigger)->GetId()};
            pausedByRun = script;
            return 0;  // as a script that ran: the trigger's update goes on
        }
        if (status != 0)
        {
            Move(thread, luaState, 1);  // the error's message, which the runner reports
        }
        ReleaseThread(script);
        return status;
    }

    int ScriptThreads::Run(lua_State* thread, int argumentCount, bool& pausedHere)
    {
        lua_State** const stateVariable = GetStateVariable();
        lua_State* const outerState = *stateVariable;
        lua_State* const outerThread = std::exchange(runningThread, thread);
        const bool outerPausing = std::exchange(pausing, false);
        *stateVariable = thread;  // the engine's own Lua calls during the script work on its thread
        const int status = reinterpret_cast<ResumeFunction>(Protocol::Get().luaThreads.resume)(thread, argumentCount);
        *stateVariable = outerState;
        pausedHere = status == 0 && pausing;
        pausing = outerPausing;
        runningThread = outerThread;
        return status;
    }

    // Lua 5.0 yields a C function's call only when no C call (lua_call, lua_pcall) runs on the thread below it and the
    // function's caller is Lua: lua_yield's own checks, which raise a Lua error otherwise.
    bool ScriptThreads::CanPause(lua_State* luaState)
    {
        const Protocol::LuaThreads& threads = Protocol::Get().luaThreads;
        const auto state = reinterpret_cast<std::uintptr_t>(luaState);
        if (luaState != runningThread || EngineMemory::Read<std::uint16_t>(state + threads.stateCCalls) != 0)
        {
            return false;
        }
        const auto callInfo = EngineMemory::Read<std::uintptr_t>(state + threads.stateCallInfo);
        return callInfo != 0 &&
               (EngineMemory::Read<std::uint8_t>(callInfo + threads.callInfoCallerState) & threads.callInfoC) == 0;
    }

    // MsgManager:ShowMsgBox in a script that can pause: its MessageBoxEvent (pausable) is raised here, before the
    // method. Pause yields the thread; another answer is the box's without showing it; none shows it (its After as
    // ever, from ScriptMessageBoxes).
    int __fastcall ScriptThreads::CallMethodHook(lua_State* luaState)
    {
        const Protocol::LuaThreads& threads = Protocol::Get().luaThreads;
        bool raised = false;
        if (enabled && luaState == runningThread && EventDispatcher::HasListeners(EngineProtocolEvent_MessageBox) &&
            reinterpret_cast<std::uintptr_t>(GameLua::ToUserData(luaState, MethodIndex)) == threads.showMessageBox &&
            CanPause(luaState))
        {
            // the binding's arguments: int msgId, bool pause (absent: true, as SpawnMessageBox passes it)
            const bool pause = GameLua::Type(luaState, PauseIndex) == static_cast<int>(GameLua::ValueType::None) ||
                               GameLua::ToBoolean(luaState, PauseIndex) != 0;
            EngineProtocolMessageBoxEvent event{EngineProtocolWorkshopServiceStage_Before,
                                                static_cast<std::int32_t>(GameLua::ToNumber(luaState, MessageIdIndex)),
                                                pause ? 1 : 0, ScriptMessageBoxes::NoAnswer, 1};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_MessageBox, &event) == EngineProtocolEventResult_Block)
            {
                if (event.result == EngineProtocolMessageBoxResult_Pause)
                {
                    pausing = true;
                    return reinterpret_cast<YieldFunction>(threads.yield)(luaState, 0);
                }
                ScriptMessageBoxes::SetRaised(event.result);
            }
            else
            {
                ScriptMessageBoxes::SetRaised(std::nullopt);
            }
            raised = true;
        }
#ifdef ENGINE_PROTOCOL_DEBUG
        const int results = MethodCallCheck::Call(luaState, originalCallMethod);
#else
        const int results = originalCallMethod(luaState);
#endif
        if (raised)
        {
            ScriptMessageBoxes::ClearRaised();  // also when the binding did not reach the box
        }
        return results;
    }

    bool ScriptThreads::Resume(std::int32_t script, std::int32_t answer)
    {
        const auto found = paused.find(script);
        if (found == paused.end())
        {
            return false;
        }
        if (runningThread != nullptr)
        {
            Log::Write("script threads: script {} not resumed inside another script", script);
            return false;
        }
        const PausedScript waiting = found->second;
        paused.erase(found);
        if (EngineTrigger::Find(waiting.triggerObjectId) != EngineObject::At<EngineTrigger>(waiting.trigger))
        {
            Log::Write("script threads: script {}'s trigger {} is gone: dropped", script, waiting.triggerObjectId);
            ReleaseThread(script);
            return false;
        }
        GameLua::PushNumber(waiting.thread, answer);  // the result of the box's call
        const char* const name = GetTriggerName(waiting.trigger);
        EngineProtocolTriggerScriptEvent starting{waiting.triggerObjectId, reinterpret_cast<void*>(waiting.trigger), name,
                                                  -1, -1, script};
        EventDispatcher::Dispatch(EngineProtocolEvent_TriggerScript, &starting);  // a resume cannot be blocked
        bool pausedHere = false;
        const int status = Run(waiting.thread, 1, pausedHere);
        std::int32_t pausedScript = 0;
        if (pausedHere)
        {
            paused[script] = waiting;
            pausedScript = script;
        }
        else
        {
            if (status != 0)
            {
                // as the trigger's update does with a failed script: logged, the trigger's script off
                const char* const message = GameLua::ToString(waiting.thread, -1);
                Log::Write("script threads: TRIGGER ERROR in '{}' (script {}) after its message box: {}", name, script,
                           message != nullptr ? message : "?");
                EngineObject::At<EngineTrigger>(waiting.trigger)->SetHasScript(false);
            }
            ReleaseThread(script);
        }
        EngineProtocolTriggerScriptFinishedEvent finished{waiting.triggerObjectId, reinterpret_cast<void*>(waiting.trigger),
                                                          name, 1, 0, pausedScript};
        EventDispatcher::Dispatch(EngineProtocolEvent_TriggerScriptFinished, &finished);
        return true;
    }

    bool ScriptThreads::Drop(std::int32_t script)
    {
        const auto found = paused.find(script);
        if (found == paused.end())
        {
            return false;
        }
        paused.erase(found);
        ReleaseThread(script);
        Log::Write("script threads: paused script {} dropped", script);
        return true;
    }

    void ScriptThreads::DropAll()
    {
        std::vector<std::int32_t> scripts;
        for (const auto& [script, waiting] : paused)
        {
            scripts.push_back(script);
        }
        for (const std::int32_t script : scripts)
        {
            Drop(script);
        }
    }
}
