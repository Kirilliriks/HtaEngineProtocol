// PlayerVehicleControl.h
//
// The player's gameplay controls, switchable per device: the key bindings (defaultkeybindings.lua)
// that drive the player's vehicle, fire its guns, zoom the camera, sound the horn, switch the
// lights and open the game's panels. Switched off, a device's presses do not reach them (its
// releases do, so nothing held stays on); the cursor, the mouse look and the game's windows
// still get the device. E.g. while the player types into an edit box:
//
//     PlayerVehicleControl::SetKeyboardGameplayControlEnabled(false);  // typing does not drive
//     ...
//     PlayerVehicleControl::SetKeyboardGameplayControlEnabled(true);

#pragma once

class PlayerVehicleControl
{
public:
    PlayerVehicleControl() = delete;

    // Keys: every key down. False when it cannot be switched in this game build.
    static bool SetKeyboardGameplayControlEnabled(bool enabled);
    static bool IsKeyboardGameplayControlEnabled();

    // Mouse: the buttons pressed (fire) and the wheel (zoom).
    static bool SetMouseGameplayControlEnabled(bool enabled);
    static bool IsMouseGameplayControlEnabled();

    // The player's actions by what they do, from every device: these (EngineProtocolPlayerAction_*
    // bits, 0: none) do not start; the menus, the map, the camera and a cutscene's skip stay.
    // A key held when the block starts is released at once. False when it cannot be blocked in
    // this game build.
    static bool SetActionsBlocked(int actions);
    static int GetActionsBlocked();

    // The hand brake held as its key holds it (the player's vehicle brakes by itself), whatever
    // the keys do, until it is let go. False when it cannot be held in this game build.
    static bool SetHandBrakeHeld(bool held);
};
