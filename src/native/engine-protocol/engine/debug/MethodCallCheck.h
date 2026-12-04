// MethodCallCheck.h - test aid, ENGINE_PROTOCOL_DEBUG builds only.
//
// Every game object method a script calls (obj:Method(...)) goes through one Lua function, the
// __call of the method objects ([hooks] object-method-call): index 1 is the method (the C++ member function),
// index 2 the object. When index 2 is not a game object (an id, nil, obj.Method instead of
// obj:Method), the game asserts in scriptContext.cpp:68 ("Very bad!!! ... some function param
// is ID but an object type is expected") without saying which call it was.
//
// The function is patched (ScriptThreads::InstallMethodCall, whose patch calls Call); such a call
// is written to engine-protocol.log first: the method's address, every argument (an id with the
// name of its object, if it exists), and what was running (the trigger whose script it is, or the
// team whose AI step).
//
// The same check also asserts when the object is a game object of another class than the
// method's (a gun's method on a vehicle), which cannot be told from outside without the
// engine's class lookup. So the engine's assertion handler is patched too: when an assertion
// comes while a method call runs on that thread, the call is written to the log the same way
// (the object with its class chain) before the game's dialog.

#pragma once

#ifdef ENGINE_PROTOCOL_DEBUG

#include <cstdint>
#include <string>
#include <string_view>

struct lua_State;

namespace Engine
{
    class MethodCallCheck
    {
    public:
        MethodCallCheck() = delete;

        // Patches the method call and the assertion handler (and the trigger and team updates,
        // to name what was running). False (and why) when it cannot.
        static bool Install(std::string& errorMessage);

        using CallMethodFunction = int(__fastcall*)(lua_State* luaState);
        // The method call, checked, then run by original.
        static int Call(lua_State* luaState, CallMethodFunction original);

    private:
        static std::uintptr_t __fastcall OnAssertionFailed(std::uintptr_t application, std::uintptr_t unused,
                                                           std::uintptr_t file, std::uintptr_t line);
        static void WriteCall(lua_State* luaState, std::string_view problem);

        using AssertionFailedFunction = std::uintptr_t(__fastcall*)(std::uintptr_t application, std::uintptr_t unused,
                                                                    std::uintptr_t file, std::uintptr_t line);
        static inline AssertionFailedFunction originalAssertionFailed = nullptr;
        static inline thread_local lua_State* runningCallState = nullptr;  // the method call running, if any
    };
}

#endif
