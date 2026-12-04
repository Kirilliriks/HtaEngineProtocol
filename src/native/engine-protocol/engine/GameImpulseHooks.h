// GameImpulseHooks.h
//
// The impulse manager ([game-impulse]): the keys and mouse buttons the key bindings name become
// impulses (IM_CAR_ACC, IM_CAR_FIRE_0, IM_UI_INVENTORY, ...), which drive the player's vehicle,
// fire its guns, zoom the camera and open the game's panels. Every key, mouse button and wheel
// event of the application's input queue reaches it through OnInputEvent. The gameplay input
// switches patch that (lazily, on the first switch-off): with a device's gameplay input off, its
// presses (key downs; mouse button downs and the wheel) do not reach the impulses, its releases
// still do, so nothing held stays on. The cursor, the mouse look and the game's windows (an edit
// box) are not changed. Every key down and up that comes here raises KeyboardInputEvent first
// (patched when a listener registers). The player's actions (driving, the guns, the inventory:
// [game-impulse] drive-impulses ...) can be blocked by their impulses: SetImpulseState is patched
// (lazily, on the first block) so a blocked impulse is not turned on; turning it off still goes
// through. An impulse held when its block starts is turned off at once (its state in the states
// map, which the player's controls read every frame), so a held key or button stops too. The hand
// brake can be held the same way (its state on, [game-impulse] hand-brake-impulse): the player's
// controls then brake the player's vehicle as the held key does; neither a key's release nor an
// action's block turns it off meanwhile.

#pragma once

#include <atomic>
#include <cstdint>
#include <string>

namespace Engine
{
    class GameImpulseHooks
    {
    public:
        GameImpulseHooks() = delete;

        // KeyboardInputEvent
        static bool Install(std::string& errorMessage);

        // device: EngineProtocolGameplayInput_Keyboard / _Mouse. False for another device or when
        // it cannot be patched (logged).
        static bool SetInputEnabled(std::int32_t device, bool enabled);
        static bool IsInputEnabled(std::int32_t device);

        // actions: EngineProtocolPlayerAction_* bits (0: none blocked). False when it cannot be
        // patched (logged).
        static bool SetActionsBlocked(std::int32_t actions);
        static std::int32_t GetActionsBlocked() { return blockedActions.load(); }

        // The hand brake's impulse held on (true) or let go (false). False when it cannot be held
        // in this game build (logged). Game thread.
        static bool SetHandBrakeHeld(bool held);

    private:
        // int __thiscall OnInputEvent(const InputEvent* event, void*), ret 0x8
        static int __fastcall OnInputEventHook(std::uintptr_t impulses, std::uintptr_t unused, std::uintptr_t event,
                                               std::uintptr_t argument);

        using OnInputEventFunction = int(__fastcall*)(std::uintptr_t impulses, std::uintptr_t unused,
                                                      std::uintptr_t event, std::uintptr_t argument);
        static inline OnInputEventFunction originalOnInputEvent = nullptr;

        // int __thiscall SetImpulseState(const ImpulseEvent* event, void* target), ret 0x8
        static int __fastcall SetImpulseStateHook(std::uintptr_t impulses, std::uintptr_t unused, std::uintptr_t event,
                                                  std::uintptr_t target);
        static bool IsImpulseBlocked(std::int32_t impulse);
        // Turns off the impulses of these actions that are on (their state only, no listeners).
        static void ReleaseHeld(std::int32_t actions);

        using SetImpulseStateFunction = int(__fastcall*)(std::uintptr_t impulses, std::uintptr_t unused,
                                                         std::uintptr_t event, std::uintptr_t target);
        static inline SetImpulseStateFunction originalSetImpulseState = nullptr;
        static inline std::atomic<std::int32_t> blockedActions{0};
        static inline std::atomic<bool> handBrakeHeld{false};
        static inline std::atomic<bool> keyboardEnabled{true};
        static inline std::atomic<bool> mouseEnabled{true};
    };
}
