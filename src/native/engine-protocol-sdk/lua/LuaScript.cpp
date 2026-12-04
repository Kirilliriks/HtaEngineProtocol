// LuaScript.cpp

#include "lua/LuaScript.h"

#include <cassert>
#include <thread>
#include <utility>

// ======================================================================================
// State shared by LuaScript and LuaValue
// ======================================================================================

namespace
{
    // Name of the table in the Lua registry that holds the values this module's C++ code keeps
    // references to: <module name>References, so neither the game's registry keys nor another
    // extension's references clash with it.
    std::string referenceTableName = "EngineProtocolReferences";

    lua_State* attachedState = nullptr;
    std::thread::id attachedThread;  // the game thread, which attaches
    int nextReferenceSlot = 1;
    std::vector<int> freeReferenceSlots;

    std::string lastError;
    bool lastCallSucceeded = true;

    int ToAbsoluteIndex(lua_State* luaState, int stackIndex)
    {
        if (stackIndex > 0 || stackIndex <= GameLua::RegistryIndex)
        {
            return stackIndex;
        }
        return GameLua::GetTop(luaState) + stackIndex + 1;
    }

    GameLua::ValueType TypeAt(lua_State* luaState, int stackIndex)
    {
        return static_cast<GameLua::ValueType>(GameLua::Type(luaState, stackIndex));
    }

    // Functions, but also the game's method objects: the engine exposes C++ methods as
    // tables/userdata with a __call metamethod (registered at start-up next to
    // GET_GLOBAL_OBJECT), so vehicle.GetPosition is not a Lua function. lua_pcall reports an
    // error if the value turns out not to be callable.
    bool IsCallable(lua_State* luaState, int stackIndex)
    {
        const GameLua::ValueType type = TypeAt(luaState, stackIndex);
        return type == GameLua::ValueType::Function || type == GameLua::ValueType::Table ||
               type == GameLua::ValueType::UserData;
    }
}

// ======================================================================================
// LuaValue
// ======================================================================================

struct LuaValue::ReferenceSlot
{
    int slotNumber;
    GameLua::ValueType type;

    ~ReferenceSlot() { LuaScript::ReleaseReference(slotNumber); }
};

bool LuaValue::AsBoolean(bool defaultValue) const
{
    const bool* boolean = std::get_if<bool>(&value);
    return boolean != nullptr ? *boolean : defaultValue;
}

double LuaValue::AsNumber(double defaultValue) const
{
    const double* number = std::get_if<double>(&value);
    return number != nullptr ? *number : defaultValue;
}

std::string_view LuaValue::AsString() const
{
    const std::string* text = std::get_if<std::string>(&value);
    return text != nullptr ? std::string_view(*text) : std::string_view();
}

GameLua::ValueType LuaValue::GetReferencedType() const
{
    const auto* reference = std::get_if<std::shared_ptr<ReferenceSlot>>(&value);
    return reference != nullptr && *reference ? (*reference)->type : GameLua::ValueType::None;
}

// ======================================================================================
// LuaScript: helpers
// ======================================================================================

// Restores the Lua stack top when it goes out of scope.
class LuaScript::StackGuard
{
public:
    explicit StackGuard(lua_State* luaState) : luaState(luaState), savedTop(GameLua::GetTop(luaState)) {}
    ~StackGuard() { GameLua::SetTop(luaState, savedTop); }

    StackGuard(const StackGuard&) = delete;
    StackGuard& operator=(const StackGuard&) = delete;

private:
    lua_State* luaState;
    int savedTop;
};

void LuaScript::SetError(std::string message)
{
    lastError = std::move(message);
    lastCallSucceeded = false;
}

lua_State* LuaScript::GetAttachedState()
{
    if (attachedState == nullptr)
    {
        SetError("the game's Lua interpreter is not available");
    }
    return attachedState;
}

void LuaScript::PushString(lua_State* luaState, std::string_view text)
{
    GameLua::PushLengthString(luaState, text.data(), text.size());
}

// Leaves the reference table on top of the stack.
void LuaScript::PushReferenceTable(lua_State* luaState)
{
    PushString(luaState, referenceTableName);
    GameLua::RawGet(luaState, GameLua::RegistryIndex);
    if (TypeAt(luaState, -1) == GameLua::ValueType::Table)
    {
        return;
    }
    GameLua::SetTop(luaState, -2);  // pop the nil

    GameLua::NewTable(luaState);
    PushString(luaState, referenceTableName);
    GameLua::PushValue(luaState, -2);
    GameLua::RawSet(luaState, GameLua::RegistryIndex);
}

void LuaScript::ReleaseReference(int slotNumber)
{
    if (attachedState == nullptr)
    {
        return;
    }
    assert(std::this_thread::get_id() == attachedThread && "a LuaValue's reference released off the game thread");
    lua_State* luaState = attachedState;
    StackGuard stackGuard(luaState);
    PushReferenceTable(luaState);
    GameLua::PushNil(luaState);
    GameLua::RawSetInteger(luaState, -2, slotNumber);
    freeReferenceSlots.push_back(slotNumber);
}

void LuaScript::PushValue(lua_State* luaState, const LuaValue& value)
{
    struct Pusher
    {
        lua_State* luaState;

        void operator()(std::monostate) const { GameLua::PushNil(luaState); }
        void operator()(bool boolean) const { GameLua::PushBoolean(luaState, boolean ? 1 : 0); }
        void operator()(double number) const { GameLua::PushNumber(luaState, number); }
        void operator()(const std::string& text) const { PushString(luaState, text); }
        void operator()(const std::shared_ptr<LuaValue::ReferenceSlot>& reference) const
        {
            if (!reference)
            {
                GameLua::PushNil(luaState);
                return;
            }
            PushReferenceTable(luaState);
            GameLua::RawGetInteger(luaState, -1, reference->slotNumber);
            GameLua::Remove(luaState, -2);  // drop the reference table, keep the value
        }
    };
    std::visit(Pusher{luaState}, value.value);
}

LuaValue LuaScript::ReadValue(lua_State* luaState, int stackIndex)
{
    stackIndex = ToAbsoluteIndex(luaState, stackIndex);
    const GameLua::ValueType type = TypeAt(luaState, stackIndex);

    switch (type)
    {
    case GameLua::ValueType::None:
    case GameLua::ValueType::Nil:
        return LuaValue();
    case GameLua::ValueType::Boolean:
        return LuaValue(GameLua::ToBoolean(luaState, stackIndex) != 0);
    case GameLua::ValueType::Number:
        return LuaValue(GameLua::ToNumber(luaState, stackIndex));
    case GameLua::ValueType::String:
    {
        const char* text = GameLua::ToString(luaState, stackIndex);
        return LuaValue(text != nullptr ? std::string_view(text) : std::string_view());
    }
    default:
        break;
    }

    // Table, userdata, function, thread: keep it alive in the reference table.
    int slotNumber;
    if (!freeReferenceSlots.empty())
    {
        slotNumber = freeReferenceSlots.back();
        freeReferenceSlots.pop_back();
    }
    else
    {
        slotNumber = nextReferenceSlot++;
    }

    {
        StackGuard stackGuard(luaState);
        PushReferenceTable(luaState);
        GameLua::PushValue(luaState, stackIndex);
        GameLua::RawSetInteger(luaState, -2, slotNumber);
    }

    LuaValue result;
    result.value = std::make_shared<LuaValue::ReferenceSlot>(slotNumber, type);
    return result;
}

std::vector<LuaValue> LuaScript::FinishCall(lua_State* luaState, int status, int resultCount)
{
    std::vector<LuaValue> results;
    if (status != 0)
    {
        const char* message = GameLua::ToString(luaState, -1);
        SetError(message != nullptr ? std::string(message) : std::string("Lua error (no message)"));
        return results;
    }

    const int firstResultIndex = GameLua::GetTop(luaState) - resultCount + 1;
    results.reserve(resultCount);
    for (int resultNumber = 0; resultNumber < resultCount; ++resultNumber)
    {
        results.push_back(ReadValue(luaState, firstResultIndex + resultNumber));
    }
    lastError.clear();
    lastCallSucceeded = true;
    return results;
}

// Called through lua_pcall with (object, key) on its stack: object[key], with metamethods.
// Indexing a value that cannot be indexed raises a Lua error, which the protected call turns
// into an error status instead of ending the game.
int __fastcall LuaScript::ProtectedGetField(lua_State* luaState)
{
    GameLua::GetTable(luaState, 1);
    return 1;
}

// Pushes object[methodName] (looked up through the object's metatable). False on failure.
bool LuaScript::PushMethod(lua_State* luaState, const LuaValue& object, std::string_view methodName)
{
    GameLua::PushClosure(luaState, &LuaScript::ProtectedGetField, 0);
    PushValue(luaState, object);
    PushString(luaState, methodName);
    const int status = GameLua::ProtectedCall(luaState, 2, 1, 0);
    if (status != 0)
    {
        FinishCall(luaState, status, 0);
        return false;
    }
    if (!IsCallable(luaState, -1))
    {
        SetError("object has no method '" + std::string(methodName) + "'");
        return false;
    }
    return true;
}

// ======================================================================================
// LuaScript: public interface
// ======================================================================================

bool LuaScript::Attach()
{
    attachedState = GameLua::GetGameState();
    attachedThread = std::this_thread::get_id();
    return attachedState != nullptr;
}

void LuaScript::SetReferenceTableName(std::string_view moduleName)
{
    referenceTableName = std::string(moduleName) + "References";
}

bool LuaScript::IsAvailable()
{
    return attachedState != nullptr;
}

LuaValue LuaScript::GetGlobal(std::string_view name)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return LuaValue();
    }
    StackGuard stackGuard(luaState);
    PushString(luaState, name);
    GameLua::RawGet(luaState, GameLua::GlobalsIndex);
    lastCallSucceeded = true;
    return ReadValue(luaState, -1);
}

bool LuaScript::SetGlobal(std::string_view name, const LuaValue& value)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return false;
    }
    StackGuard stackGuard(luaState);
    PushString(luaState, name);
    PushValue(luaState, value);
    GameLua::RawSet(luaState, GameLua::GlobalsIndex);
    lastCallSucceeded = true;
    return true;
}

std::vector<LuaValue> LuaScript::CallFunctionWithResults(std::string_view globalFunctionName,
                                                         std::initializer_list<LuaValue> arguments, int resultCount)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return {};
    }
    StackGuard stackGuard(luaState);

    PushString(luaState, globalFunctionName);
    GameLua::RawGet(luaState, GameLua::GlobalsIndex);
    if (!IsCallable(luaState, -1))
    {
        SetError("global function '" + std::string(globalFunctionName) + "' does not exist");
        return {};
    }
    for (const LuaValue& argument : arguments)
    {
        PushValue(luaState, argument);
    }
    const int status = GameLua::ProtectedCall(luaState, static_cast<int>(arguments.size()), resultCount, 0);
    return FinishCall(luaState, status, resultCount);
}

LuaValue LuaScript::CallFunction(std::string_view globalFunctionName, std::initializer_list<LuaValue> arguments)
{
    std::vector<LuaValue> results = CallFunctionWithResults(globalFunctionName, arguments, 1);
    return results.empty() ? LuaValue() : results.front();
}

std::vector<LuaValue> LuaScript::CallMethodWithResults(const LuaValue& object, std::string_view methodName,
                                                       std::initializer_list<LuaValue> arguments, int resultCount)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return {};
    }
    if (!object.IsReference())
    {
        SetError("cannot call method '" + std::string(methodName) + "' on a value that is not an object");
        return {};
    }
    StackGuard stackGuard(luaState);
    if (!PushMethod(luaState, object, methodName))
    {
        return {};
    }

    // method(object, arguments...)
    PushValue(luaState, object);
    for (const LuaValue& argument : arguments)
    {
        PushValue(luaState, argument);
    }
    const int status = GameLua::ProtectedCall(luaState, static_cast<int>(arguments.size()) + 1, resultCount, 0);
    return FinishCall(luaState, status, resultCount);
}

LuaValue LuaScript::CallMethod(const LuaValue& object, std::string_view methodName,
                               std::initializer_list<LuaValue> arguments)
{
    std::vector<LuaValue> results = CallMethodWithResults(object, methodName, arguments, 1);
    return results.empty() ? LuaValue() : results.front();
}

LuaValue LuaScript::GetField(const LuaValue& object, std::string_view fieldName)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return LuaValue();
    }
    StackGuard stackGuard(luaState);
    GameLua::PushClosure(luaState, &LuaScript::ProtectedGetField, 0);
    PushValue(luaState, object);
    PushString(luaState, fieldName);
    const int status = GameLua::ProtectedCall(luaState, 2, 1, 0);
    std::vector<LuaValue> results = FinishCall(luaState, status, 1);
    return results.empty() ? LuaValue() : results.front();
}

LuaValue LuaScript::CreateTable()
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return LuaValue();
    }
    StackGuard stackGuard(luaState);
    GameLua::NewTable(luaState);
    lastCallSucceeded = true;
    return ReadValue(luaState, -1);
}

bool LuaScript::SetTableField(const LuaValue& table, std::string_view fieldName, const LuaValue& value)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return false;
    }
    if (table.GetReferencedType() != GameLua::ValueType::Table)
    {
        SetError("cannot set field '" + std::string(fieldName) + "': value is not a table");
        return false;
    }
    StackGuard stackGuard(luaState);
    PushValue(luaState, table);
    PushString(luaState, fieldName);
    PushValue(luaState, value);
    GameLua::RawSet(luaState, -3);
    lastCallSucceeded = true;
    return true;
}

bool LuaScript::SetTableElement(const LuaValue& table, int index, const LuaValue& value)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return false;
    }
    if (table.GetReferencedType() != GameLua::ValueType::Table)
    {
        SetError("cannot set element " + std::to_string(index) + ": value is not a table");
        return false;
    }
    StackGuard stackGuard(luaState);
    PushValue(luaState, table);
    PushValue(luaState, value);
    GameLua::RawSetInteger(luaState, -2, index);
    lastCallSucceeded = true;
    return true;
}

std::string LuaScript::ToDisplayString(const LuaValue& value)
{
    return std::string(CallFunction("tostring", {value}).AsString());
}

bool LuaScript::LastCallSucceeded()
{
    return lastCallSucceeded;
}

const std::string& LuaScript::GetLastError()
{
    return lastError;
}

bool LuaScript::RegisterNativeTable(std::string_view tableName, std::initializer_list<NativeFunctionEntry> functions)
{
    lua_State* luaState = GetAttachedState();
    if (luaState == nullptr)
    {
        return false;
    }
    StackGuard stackGuard(luaState);

    PushString(luaState, tableName);
    GameLua::NewTable(luaState);
    for (const NativeFunctionEntry& entry : functions)
    {
        PushString(luaState, entry.name);
        GameLua::PushClosure(luaState, entry.function, 0);
        GameLua::RawSet(luaState, -3);
    }
    GameLua::RawSet(luaState, GameLua::GlobalsIndex);
    lastCallSucceeded = true;
    return true;
}

int LuaScript::GetArgumentCount(lua_State* luaState)
{
    return GameLua::GetTop(luaState);
}

LuaValue LuaScript::GetArgument(lua_State* luaState, int argumentNumber)
{
    if (argumentNumber < 1 || argumentNumber > GameLua::GetTop(luaState))
    {
        return LuaValue();
    }
    return ReadValue(luaState, argumentNumber);
}

int LuaScript::ReturnValues(lua_State* luaState, std::initializer_list<LuaValue> values)
{
    for (const LuaValue& value : values)
    {
        PushValue(luaState, value);
    }
    return static_cast<int>(values.size());
}
