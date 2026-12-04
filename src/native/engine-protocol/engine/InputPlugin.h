// InputPlugin.h
//
// The game's input plugin (its own input_di8.dll, renamed input_di8_orig.dll behind EngineProtocol's
// loader). The application calls its object's Update once per frame, then reads the mouse from
// it: the axes dx, dy, wheel and the buttons, each through GetAxis. Both are patched - [input] in
// the engine data file - to raise MouseInputEvent after Update; when a listener blocks it, GetAxis
// gives 0 for the mouse's axes until the next Update, so the game neither moves its cursor and
// camera nor sees a button held (no fire).
// Tests and automation give input as the player's: a key's change goes into the plugin's own ring
// of keyboard events (its AddKeyboardEvent, as its thread does), the mouse's movement and buttons
// are added to what the plugin's axes give the game.

#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace Engine
{
    class InputPlugin
    {
    public:
        InputPlugin() = delete;

        static bool Install(std::string& errorMessage);

        // Headless: the plugin's update is skipped (its devices are not read).
        static void SetUpdateSkipped(bool skipped) { updateSkipped = skipped; }

        // A key's change (keyCode a DIK code) given to the game as the player's, read with the
        // frame's other keys; shift: as with a Shift key held. False: no input plugin, or its
        // [input] keyboard data is missing or does not match the loaded plugin. Game thread.
        static bool InjectKey(int keyCode, bool pressed, bool shift);
        // Movement added to the next Update's (the cursor moves by deltaX / deltaY pixels), the
        // buttons (bit n: button n) held from the next Update on until the next call, both on top
        // of the mouse's own. False: the plugin cannot be patched. Game thread.
        static bool InjectMouse(int deltaX, int deltaY, int wheel, std::uint32_t buttons);

    private:
        // void __thiscall Update() / int __thiscall GetAxis(int index)
        static void __fastcall Update(std::uintptr_t input, std::uintptr_t unused);
        static int __fastcall GetAxis(std::uintptr_t input, std::uintptr_t unused, int index);
        // an axis as the game reads it: the plugin's, with the injected mouse
        static int ReadAxis(std::uintptr_t input, int index);
        // void __thiscall AddKeyboardEvent(const KeyboardEvent* event), ret 0x4
        using AddKeyboardEventFunction = void(__fastcall*)(std::uintptr_t input, std::uintptr_t unused,
                                                           const void* event);

        // the mouse's axes: 0 dx, 1 dy, 2 wheel, 3 the buttons held (bits)
        static constexpr int MouseDeltaXAxis = 0;
        static constexpr int MouseDeltaYAxis = 1;
        static constexpr int MouseWheelAxis = 2;
        static constexpr int MouseButtonsAxis = 3;

        using UpdateFunction = void(__fastcall*)(std::uintptr_t input, std::uintptr_t unused);
        using GetAxisFunction = int(__fastcall*)(std::uintptr_t input, std::uintptr_t unused, int index);
        static inline UpdateFunction originalUpdate = nullptr;
        static inline GetAxisFunction originalGetAxis = nullptr;
        static inline bool mouseBlocked = false;  // this frame's MouseInputEvent was blocked (main thread)
        static inline bool updateSkipped = false;
        // InjectMouse's movement (dx, dy, wheel) for the next Update, the current frame's, the buttons held
        static inline std::array<int, 3> pendingMovement{};
        static inline std::array<int, 3> frameMovement{};
        static inline std::uint32_t injectedButtons = 0;
        static inline AddKeyboardEventFunction addKeyboardEvent = nullptr;  // checked against the loaded plugin
    };
}
