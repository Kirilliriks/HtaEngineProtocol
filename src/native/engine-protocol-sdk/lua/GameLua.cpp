// GameLua.cpp

#include "lua/GameLua.h"

namespace
{
    void** stateVariable = nullptr;

    template <typename Function>
    void BindFunction(Function& function, void* address)
    {
        function = reinterpret_cast<Function>(address);
    }
}

lua_State* GameLua::GetGameState()
{
    return stateVariable != nullptr ? static_cast<lua_State*>(*stateVariable) : nullptr;
}

void GameLua::Bind(const EngineProtocolLuaApi& addresses)
{
    stateVariable = addresses.stateVariable;
    BindFunction(GetTop, addresses.getTop);
    BindFunction(SetTop, addresses.setTop);
    BindFunction(Remove, addresses.remove);
    BindFunction(Insert, addresses.insert);
    BindFunction(PushValue, addresses.pushValue);
    BindFunction(Type, addresses.type);
    BindFunction(IsNumber, addresses.isNumber);
    BindFunction(ToNumber, addresses.toNumber);
    BindFunction(ToBoolean, addresses.toBoolean);
    BindFunction(ToString, addresses.toString);
    BindFunction(ToUserData, addresses.toUserData);
    BindFunction(PushNil, addresses.pushNil);
    BindFunction(PushNumber, addresses.pushNumber);
    BindFunction(PushLengthString, addresses.pushLengthString);
    BindFunction(PushClosure, addresses.pushClosure);
    BindFunction(PushBoolean, addresses.pushBoolean);
    BindFunction(GetTable, addresses.getTable);
    BindFunction(RawGet, addresses.rawGet);
    BindFunction(RawGetInteger, addresses.rawGetInteger);
    BindFunction(NewTable, addresses.newTable);
    BindFunction(SetTable, addresses.setTable);
    BindFunction(RawSet, addresses.rawSet);
    BindFunction(RawSetInteger, addresses.rawSetInteger);
    BindFunction(ProtectedCall, addresses.protectedCall);
}
