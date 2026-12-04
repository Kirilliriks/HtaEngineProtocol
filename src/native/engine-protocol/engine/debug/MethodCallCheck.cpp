// MethodCallCheck.cpp - test aid, ENGINE_PROTOCOL_DEBUG builds only.

#include "engine/debug/MethodCallCheck.h"

#ifdef ENGINE_PROTOCOL_DEBUG

#include "protocol/Protocol.h"
#include "engine/ScriptThreads.h"
#include "engine/TeamHooks.h"
#include "engine/TriggerHooks.h"
#include "logging/Log.h"
#include "lua/GameLua.h"
#include "memory/CodePatcher.h"
#include "objects/EngineObject.h"

#include <cmath>
#include <format>
#include <string>
#include <utility>

namespace Engine
{
    namespace
    {
        constexpr int MethodIndex = 1;
        constexpr int ObjectIndex = 2;
        constexpr std::size_t MaximumTextLength = 80;
        constexpr std::size_t MaximumFileNameLength = 260;

        // A number that may be an object id: which object it is here, if any.
        std::string DescribeObjectId(double value)
        {
            if (value != std::floor(value) || value < 0.0 || value > 2147483647.0)
            {
                return std::string();
            }
            const EngineObject* const object = EngineObject::Find(static_cast<int>(value));
            return object != nullptr ? std::format(" = object '{}'", object->GetName()) : " (no object with that id)";
        }

        // A game object in Lua (userdata): its block holds the object pointer. Its name and class
        // chain, or the raw address when that does not read as an object.
        std::string DescribeGameObject(void* userData)
        {
            const std::uintptr_t block = reinterpret_cast<std::uintptr_t>(userData);
            if (block == 0)
            {
                return "userdata (null)";
            }
            for (const std::uintptr_t address : {EngineMemory::Read<std::uintptr_t>(block), block})
            {
                if (address == 0)
                {
                    continue;
                }
                const EngineObject* const object = EngineObject::At(address);
                if (const EngineClass objectClass = object->GetClass(); objectClass.IsValid())
                {
                    return std::format("game object '{}' ({})", object->GetName(), objectClass.DescribeChain());
                }
            }
            return std::format("userdata 0x{:08X} (not readable as a game object)", block);
        }

        std::string DescribeValue(lua_State* luaState, int index)
        {
            using GameLua::ValueType;
            switch (static_cast<ValueType>(GameLua::Type(luaState, index)))
            {
            case ValueType::None:
                return "nothing";
            case ValueType::Nil:
                return "nil";
            case ValueType::Boolean:
                return GameLua::ToBoolean(luaState, index) != 0 ? "true" : "false";
            case ValueType::Number:
            {
                const double value = GameLua::ToNumber(luaState, index);
                return std::format("number {}{}", value, DescribeObjectId(value));
            }
            case ValueType::String:
            {
                const char* text = GameLua::ToString(luaState, index);
                return std::format("string '{}'", std::string_view(text != nullptr ? text : "").substr(0, MaximumTextLength));
            }
            case ValueType::Table:
                return "table";
            case ValueType::Function:
                return "function";
            case ValueType::LightUserData:
                return std::format("light userdata 0x{:08X}",
                                   reinterpret_cast<std::uintptr_t>(GameLua::ToUserData(luaState, index)));
            case ValueType::UserData:
                return DescribeGameObject(GameLua::ToUserData(luaState, index));
            case ValueType::Thread:
                return "thread";
            }
            return "unknown";
        }

        std::string DescribeRunning()
        {
            if (const std::string triggerName = TriggerHooks::GetRunningTriggerName(); !triggerName.empty())
            {
                return std::format("trigger '{}' (its script)", triggerName);
            }
            if (const int teamObjectId = TeamHooks::GetRunningTeamObjectId(); teamObjectId >= 0)
            {
                const EngineObject* const team = EngineObject::Find(teamObjectId);
                return std::format("AI step of team {} '{}'", teamObjectId, team != nullptr ? team->GetName() : "?");
            }
            return "no trigger script or team AI step (another engine callback)";
        }
    }

    bool MethodCallCheck::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (!ScriptThreads::InstallMethodCall(errorMessage))
        {
            return false;
        }
        if (!CodePatcher::Install(hooks.assertionFailed, &OnAssertionFailed, originalAssertionFailed, errorMessage))
        {
            errorMessage = "calls are checked, but assertions are not: " + errorMessage;
            return false;
        }
        // what was running: the trigger and team updates note it (cheap without listeners)
        if (std::string runningError; !TriggerHooks::Install(runningError) || !TeamHooks::Install(runningError))
        {
            Log::Write("diagnostic: bad calls will not name the trigger or team running them: {}", runningError);
        }
        return true;
    }

    // Runs inside the game's Lua: a bad call is logged, then the game does what it always does.
    int MethodCallCheck::Call(lua_State* luaState, CallMethodFunction original)
    {
        if (GameLua::Type(luaState, ObjectIndex) != static_cast<int>(GameLua::ValueType::UserData))
        {
            WriteCall(luaState, "on something that is not a game object - the game asserts (scriptContext.cpp:68)");
        }
        lua_State* const outerCallState = std::exchange(runningCallState, luaState);  // a method may call another
        const int result = original(luaState);
        runningCallState = outerCallState;
        return result;
    }

    // Any engine assertion (before its dialog): the method call it came from, if one runs here.
    std::uintptr_t __fastcall MethodCallCheck::OnAssertionFailed(std::uintptr_t application, std::uintptr_t unused,
                                                                 std::uintptr_t file, std::uintptr_t line)
    {
        const std::string_view fileName = EngineMemory::ReadText(file, MaximumFileNameLength);
        if (runningCallState != nullptr)
        {
            WriteCall(runningCallState, std::format("and the game asserted in it ({}, {})", fileName, line));
        }
        else
        {
            Log::Write("diagnostic: the game asserted ({}, {}) outside a game object method call; running: {}", fileName,
                       line, DescribeRunning());
        }
        return originalAssertionFailed(application, unused, file, line);
    }

    void MethodCallCheck::WriteCall(lua_State* luaState, std::string_view problem)
    {
        std::string arguments;
        const int top = GameLua::GetTop(luaState);
        for (int index = ObjectIndex; index <= top; ++index)
        {
            arguments += std::format("{}{}: {}", arguments.empty() ? "" : ", ", index - ObjectIndex,
                                     DescribeValue(luaState, index));
        }
        Log::Write("diagnostic: a script called a game object method (function 0x{:08X}) {}; object: {}; "
                   "arguments [{}]; running: {}",
                   reinterpret_cast<std::uintptr_t>(GameLua::ToUserData(luaState, MethodIndex)), problem,
                   DescribeValue(luaState, ObjectIndex), arguments, DescribeRunning());
    }
}

#endif
