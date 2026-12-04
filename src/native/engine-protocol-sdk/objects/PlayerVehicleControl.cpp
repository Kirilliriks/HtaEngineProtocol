// PlayerVehicleControl.cpp

#include "objects/PlayerVehicleControl.h"

#include "EngineProtocol.h"

bool PlayerVehicleControl::SetKeyboardGameplayControlEnabled(bool enabled)
{
    return EngineProtocol::GetApi().SetGameplayInputEnabled(EngineProtocolGameplayInput_Keyboard, enabled ? 1 : 0) != 0;
}

bool PlayerVehicleControl::IsKeyboardGameplayControlEnabled()
{
    return EngineProtocol::GetApi().IsGameplayInputEnabled(EngineProtocolGameplayInput_Keyboard) != 0;
}

bool PlayerVehicleControl::SetMouseGameplayControlEnabled(bool enabled)
{
    return EngineProtocol::GetApi().SetGameplayInputEnabled(EngineProtocolGameplayInput_Mouse, enabled ? 1 : 0) != 0;
}

bool PlayerVehicleControl::IsMouseGameplayControlEnabled()
{
    return EngineProtocol::GetApi().IsGameplayInputEnabled(EngineProtocolGameplayInput_Mouse) != 0;
}

bool PlayerVehicleControl::SetActionsBlocked(int actions)
{
    return EngineProtocol::GetApi().SetPlayerActionsBlocked(actions) != 0;
}

int PlayerVehicleControl::GetActionsBlocked()
{
    return EngineProtocol::GetApi().GetPlayerActionsBlocked();
}

bool PlayerVehicleControl::SetHandBrakeHeld(bool held)
{
    return EngineProtocol::GetApi().SetPlayerHandBrakeHeld(held ? 1 : 0) != 0;
}
