// LuaScript.h
//
// Static utility class for running Lua from C++ inside the game.
//
// It is a thin wrapper over the functions that already exist in the game's Lua: the game's
// own scripts in data\scripts are left exactly as they are, and every call goes through them
// by name, the same way Lua code would call them:
//
//     LuaValue vehicle  = LuaScript::CallFunction("GetPlayerVehicle");
//     LuaValue position = LuaScript::CallMethod(vehicle, "GetPosition");
//     LuaScript::CallMethod(vehicle, "SetThrottle", {0.8});
//
// Every call is protected (lua_pcall): a Lua error is returned as a failed call with its
// message in GetLastError(), it never unwinds through C++ or stops the game. The Lua stack
// is always left exactly as it was found.
//
// Rules:
//   * Only call from the game's main thread (a native function that Lua is calling).
//     Lua is not thread safe.
//   * Call Attach() once first (EngineProtocol and the SDK's extension start do).
//   * Each module (engine-protocol.dll, every extension) has its own state and reference table.

#pragma once

#include "lua/GameLua.h"
#include "lua/LuaValue.h"

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

class LuaScript
{
public:
    LuaScript() = delete;

    // Picks up the game's interpreter: the game creates it once while hta.exe starts (0x00623550,
    // from a global object's constructor, before it loads the input plugin) and closes it only
    // when it exits. False when it does not exist.
    static bool Attach();

    // Before the first Attach: the module's name (references are kept in the registry table
    // <moduleName>References).
    static void SetReferenceTableName(std::string_view moduleName);
    static bool IsAvailable();

    // ---- globals ----------------------------------------------------------------------------
    static LuaValue GetGlobal(std::string_view name);
    static bool SetGlobal(std::string_view name, const LuaValue& value);

    // ---- calls ------------------------------------------------------------------------------
    // Calls a global function (from data\scripts, a game built-in, or EngineProtocol's own) and returns its
    // first result (nil when it failed; see LastCallSucceeded()).
    static LuaValue CallFunction(std::string_view globalFunctionName, std::initializer_list<LuaValue> arguments = {});

    // Same, returning up to resultCount results.
    static std::vector<LuaValue> CallFunctionWithResults(std::string_view globalFunctionName,
                                                         std::initializer_list<LuaValue> arguments, int resultCount);

    // object:methodName(arguments...), e.g. a vehicle's GetPosition or SetThrottle.
    static LuaValue CallMethod(const LuaValue& object, std::string_view methodName,
                               std::initializer_list<LuaValue> arguments = {});

    static std::vector<LuaValue> CallMethodWithResults(const LuaValue& object, std::string_view methodName,
                                                       std::initializer_list<LuaValue> arguments, int resultCount);

    // object.fieldName (goes through metatables like Lua code does, but protected).
    static LuaValue GetField(const LuaValue& object, std::string_view fieldName);

    // ---- tables -----------------------------------------------------------------------------
    // A new empty Lua table, e.g. for functions that take named arguments:
    //     LuaValue arguments = LuaScript::CreateTable();
    //     LuaScript::SetTableField(arguments, "prototypeName", "Ural01");
    static LuaValue CreateTable();

    // table[fieldName] = value (raw: no metamethods). Only for plain tables.
    static bool SetTableField(const LuaValue& table, std::string_view fieldName, const LuaValue& value);

    // table[index] = value (raw). Lists for the game's scripts are indexed from 1.
    static bool SetTableElement(const LuaValue& table, int index, const LuaValue& value);

    // What Lua's tostring(value) returns.
    static std::string ToDisplayString(const LuaValue& value);

    static bool LastCallSucceeded();
    static const std::string& GetLastError();

    // ---- native functions -------------------------------------------------------------------
    struct NativeFunctionEntry
    {
        std::string_view name;
        GameLua::NativeFunction function;
    };

    // Creates (or replaces) the global table tableName with the given C++ functions, so Lua
    // can call tableName.name(...).
    static bool RegisterNativeTable(std::string_view tableName, std::initializer_list<NativeFunctionEntry> functions);

    // Helpers for writing native functions.
    static int GetArgumentCount(lua_State* luaState);
    static LuaValue GetArgument(lua_State* luaState, int argumentNumber);  // 1-based
    static int ReturnValues(lua_State* luaState, std::initializer_list<LuaValue> values);

private:
    friend class LuaValue;

    class StackGuard;

    static lua_State* GetAttachedState();
    static void PushString(lua_State* luaState, std::string_view text);
    static void PushValue(lua_State* luaState, const LuaValue& value);
    static LuaValue ReadValue(lua_State* luaState, int stackIndex);
    static void PushReferenceTable(lua_State* luaState);
    static void ReleaseReference(int slotNumber);
    static std::vector<LuaValue> FinishCall(lua_State* luaState, int status, int resultCount);
    static bool PushMethod(lua_State* luaState, const LuaValue& object, std::string_view methodName);
    static int __fastcall ProtectedGetField(lua_State* luaState);
    static void SetError(std::string message);
};
