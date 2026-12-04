// EngineRadar.cpp

#include "objects/EngineRadar.h"

#include "EngineProtocol.h"
#include "lua/LuaScript.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineWindow.h"
#include "truxx/game/uiWindows/MainWindows/RadarWnd.h"

std::optional<RadarState> EngineRadar::GetState()
{
    const EngineWindow* const radar = EngineUserInterface::GetWindow(hta::RadarWnd::WindowId);
    if (radar == nullptr || !radar->IsKindOf(EngineClasses::RadarWindow))
    {
        return std::nullopt;
    }
    const hta::RadarWnd& game = *hta::RadarWnd::At(reinterpret_cast<std::uintptr_t>(radar));
    RadarState state;
    state.showNavPoints = game.showNavPoints != 0;
    state.showVehicles = game.showVehicles != 0;
    state.showTurrets = game.showTurrets != 0;
    state.showDistances = game.showDistances != 0;
    state.scanRadius = game.scanRadius;
    return state;
}

bool EngineRadar::SetState(const RadarState& state)
{
    if (!LuaScript::IsAvailable())
    {
        return false;
    }
    const LuaValue radar = LuaScript::GetGlobal("Radar");
    if (radar.IsNil())
    {
        return false;
    }
    bool succeeded = true;
    const auto call = [&radar, &succeeded](std::string_view method, const LuaValue& argument) {
        LuaScript::CallMethod(radar, method, {argument});
        succeeded = succeeded && LuaScript::LastCallSucceeded();
    };
    call("AllowNavPoints", LuaValue(state.showNavPoints));
    call("AllowVehicles", LuaValue(state.showVehicles));
    call("AllowTurrets", LuaValue(state.showTurrets));
    call("AllowDistances", LuaValue(state.showDistances));
    call("SetScanRadius", state.scanRadius);
    return succeeded;
}
