// GameLua.h
//
// The Lua 5.0 interpreter that is statically linked into the game's executable.
//
// The game does not export these functions; their addresses come from the engine data file of
// the running game build, which engine-protocol.dll hands to every module (EngineProtocolLuaApi),
// bound by EngineProtocol::Bind. The whole Lua library in hta.exe was compiled with the __fastcall
// convention: the lua_State pointer is passed in ECX, the second integer argument in EDX,
// every further argument on the stack, and the callee removes its stack arguments. Native
// functions registered into this Lua must use the same convention (see NativeFunction).
//
// Until Bind has been called every function pointer is null and GetGameState() returns null.

#pragma once

#include "EngineProtocolApi.h"

#include <cstddef>
#include <cstdint>

struct lua_State;  // opaque, owned by the game

namespace GameLua
{
    // Pseudo-indices and value types of Lua 5.0.
    constexpr int RegistryIndex = -10000;
    constexpr int GlobalsIndex = -10001;

    enum class ValueType : int
    {
        None = -1,
        Nil = 0,
        Boolean = 1,
        LightUserData = 2,
        Number = 3,
        String = 4,
        Table = 5,
        Function = 6,
        UserData = 7,
        Thread = 8,
    };

    // A C++ function callable from Lua: receives the interpreter, returns the number of
    // results it left on the Lua stack.
    using NativeFunction = int(__fastcall*)(lua_State* luaState);

    // The game's lua_State (null before Bind or before the game created its interpreter).
    lua_State* GetGameState();

    // ---- function types -----------------------------------------------------------
    using GetTopFunction = int(__fastcall*)(lua_State* luaState);
    using SetTopFunction = void(__fastcall*)(lua_State* luaState, int index);
    using StackIndexFunction = void(__fastcall*)(lua_State* luaState, int index);
    using TypeFunction = int(__fastcall*)(lua_State* luaState, int index);
    using IsNumberFunction = int(__fastcall*)(lua_State* luaState, int index);
    using ToNumberFunction = double(__fastcall*)(lua_State* luaState, int index);
    using ToBooleanFunction = int(__fastcall*)(lua_State* luaState, int index);
    using ToStringFunction = const char*(__fastcall*)(lua_State* luaState, int index);
    using ToUserDataFunction = void*(__fastcall*)(lua_State* luaState, int index);
    using PushNilFunction = void(__fastcall*)(lua_State* luaState);
    using PushNumberFunction = void(__fastcall*)(lua_State* luaState, double value);
    using PushLengthStringFunction = void(__fastcall*)(lua_State* luaState, const char* text, std::size_t length);
    using PushClosureFunction = void(__fastcall*)(lua_State* luaState, NativeFunction function, int upvalueCount);
    using PushBooleanFunction = void(__fastcall*)(lua_State* luaState, int value);
    using TableAccessFunction = void(__fastcall*)(lua_State* luaState, int tableIndex);
    using TableIntegerAccessFunction = void(__fastcall*)(lua_State* luaState, int tableIndex, int key);
    using NewTableFunction = void(__fastcall*)(lua_State* luaState);
    using ProtectedCallFunction = int(__fastcall*)(lua_State* luaState, int argumentCount, int resultCount, int errorHandlerIndex);

    // ---- the functions in the game (bound by Bind) ----------------------------------
    // Name in the Lua 5.0 C API
    inline GetTopFunction GetTop = nullptr;                      // lua_gettop
    inline SetTopFunction SetTop = nullptr;                      // lua_settop
    inline StackIndexFunction Remove = nullptr;                  // lua_remove
    inline StackIndexFunction Insert = nullptr;                  // lua_insert
    inline StackIndexFunction PushValue = nullptr;               // lua_pushvalue
    inline TypeFunction Type = nullptr;                          // lua_type
    inline IsNumberFunction IsNumber = nullptr;                  // lua_isnumber
    inline ToNumberFunction ToNumber = nullptr;                  // lua_tonumber
    inline ToBooleanFunction ToBoolean = nullptr;                // lua_toboolean
    inline ToStringFunction ToString = nullptr;                  // lua_tostring
    inline ToUserDataFunction ToUserData = nullptr;              // lua_touserdata
    inline PushNilFunction PushNil = nullptr;                    // lua_pushnil
    inline PushNumberFunction PushNumber = nullptr;              // lua_pushnumber
    inline PushLengthStringFunction PushLengthString = nullptr;  // lua_pushlstring
    inline PushClosureFunction PushClosure = nullptr;            // lua_pushcclosure
    inline PushBooleanFunction PushBoolean = nullptr;            // lua_pushboolean
    inline TableAccessFunction GetTable = nullptr;               // lua_gettable
    inline TableAccessFunction RawGet = nullptr;                 // lua_rawget
    inline TableIntegerAccessFunction RawGetInteger = nullptr;   // lua_rawgeti
    inline NewTableFunction NewTable = nullptr;                  // lua_newtable
    inline TableAccessFunction SetTable = nullptr;               // lua_settable
    inline TableAccessFunction RawSet = nullptr;                 // lua_rawset
    inline TableIntegerAccessFunction RawSetInteger = nullptr;   // lua_rawseti
    inline ProtectedCallFunction ProtectedCall = nullptr;        // lua_pcall

    // Points the functions above (and GetGameState) at the game's Lua.
    void Bind(const EngineProtocolLuaApi& addresses);
}
