// ScriptThreads.h
//
// A trigger's script that can pause at a message box and go on later from the same line.
//
// The game runs a trigger's script in one call (Trigger::Update -> the script runner -> lua_pcall), so a message box
// (Lua SpawnMessageBox -> MsgManager:ShowMsgBox) holds the whole game until it is answered. With SetEnabled(true) the
// runner's lua_pcall of a trigger's script is replaced: the script runs on a Lua thread of its own (Lua 5.0's
// coroutines: [lua] newthread, resume), the game's Lua state variable that thread meanwhile, so every engine call in
// the script works on it as it would on the game's state. A MessageBoxEvent listener may then answer a box Pause
// (EngineProtocolMessageBoxResult_Pause): the method call (the __call of the game's object methods, [hooks]
// object-method-call) yields the thread, the runner's call returns as if the script had ended (the trigger's update
// goes on), and TriggerScriptFinishedEvent names the paused script. Resume(script, answer) runs it on from the box,
// whose call returns the answer; Drop forgets it without running the rest. A trigger fired again while a run of its
// script waits runs it again (another thread): a TriggerScriptEvent listener may block that run.
//
// A box pauses only where Lua 5.0 can yield: the call comes straight from the script's Lua (no C call of the engine
// in between, [lua] state-c-calls and call-info-caller-state); elsewhere it is an ordinary box (pausable 0).
// A level's load (Server::Init) drops every paused script: its objects are gone. Game thread only.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <map>
#include <string>

struct lua_State;

namespace Engine
{
    class ScriptThreads
    {
    public:
        ScriptThreads() = delete;

        // On (patches the runner's call and the object method call), or off (paused scripts dropped). False (and
        // why) when it cannot be switched on.
        static bool SetEnabled(bool enabled, std::string& errorMessage);
        static bool IsEnabled() { return enabled; }

        // Trigger::Update: its trigger's script runs next (the runner's next lua_pcall is that script's), and after
        // it: the paused script it left (0: none).
        static void BeginTriggerRun(std::uintptr_t trigger);
        static std::int32_t EndTriggerRun();

        // The paused script goes on, its message box's call answering answer: TriggerScriptEvent (resumedScript)
        // before, TriggerScriptFinishedEvent (pausedScript again when it pauses at another box) after. False when no
        // such script waits (or a script is running on this thread).
        static bool Resume(std::int32_t script, std::int32_t answer);
        // The paused script is forgotten without running the rest of it.
        static bool Drop(std::int32_t script);
        static void DropAll();

        // The __call of the game's object methods, shared with MethodCallCheck (ENGINE_PROTOCOL_DEBUG).
        static bool InstallMethodCall(std::string& errorMessage);

    private:
        struct PausedScript
        {
            lua_State* thread = nullptr;
            std::uintptr_t trigger = 0;
            std::int32_t triggerObjectId = -1;
        };

        // int lua_pcall(L, int nargs, int nresults, int errfunc) at the runner's call
        static int __fastcall ProtectedCallHook(lua_State* luaState, int argumentCount, int resultCount,
                                                int errorHandler);
        static int __fastcall CallMethodHook(lua_State* luaState);
        // the thread runs (lua_resume) as the game's state; true when it paused at a box
        static int Run(lua_State* thread, int argumentCount, bool& pausedHere);
        // a message box's method call that may pause: straight from the running script thread's Lua
        static bool CanPause(lua_State* luaState);

        using ProtectedCallFunction = int(__fastcall*)(lua_State* luaState, int argumentCount, int resultCount,
                                                       int errorHandler);
        using CallMethodFunction = int(__fastcall*)(lua_State* luaState);
        static inline ProtectedCallFunction originalProtectedCall = nullptr;
        static inline CallMethodFunction originalCallMethod = nullptr;

        static inline bool enabled = false;
        static inline std::uintptr_t pendingTrigger = 0;  // BeginTriggerRun: its script is the runner's next call
        static inline std::int32_t pausedByRun = 0;       // the script the last trigger run left paused
        static inline lua_State* runningThread = nullptr; // the script thread running now
        static inline bool pausing = false;               // its box asked to pause
        static inline std::int32_t nextScript = 1;
        static inline std::map<std::int32_t, PausedScript> paused;
    };
}
