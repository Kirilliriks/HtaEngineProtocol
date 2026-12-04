// Headless.h
//
// A game nobody watches or plays (a dedicated server) runs headless:
//  - its window stays hidden and never takes the focus (the window's procedure takes "show" and
//    "activate" out of every position change, and it has no taskbar button);
//  - its frames are not rendered: the application's render switch is off (kept off when the game
//    turns it on), so a frame is the update alone - no scene, interface or Present, the larger
//    part of a frame's work; any other Present is skipped (a hidden window's Present waits for
//    the desktop compositor, seconds at a time);
//  - the input plugin reads no device (DirectInput's devices are foreground ones: an inactive
//    window's update retries their acquire);
//  - its sound is silent: the game's music, speech and effects volumes 0, set as the options' sound
//    page sets them, but not stored in the volumes' console variables (data\config.cfg keeps the
//    player's);
//  - the game runs as with an active window ([test-patches] pump-never-wait: it never waits for
//    window messages; run-update-inactive: the update every frame);
//  - the cinema panel's lines go on: a cutscene's voiced lines show and end in the panel's Draw, and
//    the cutscene waits for them ([cinema-panel]), so each frame (OnFrame) the shown panel's Draw
//    runs for its lines, its drawing left out ([hooks] cinema-panel-base-draw-call);
//  - Windows does not throttle the process as a background one (its power throttling of execution
//    speed and timer resolution: a hidden process otherwise ran a frame in seconds);
//  - its window never confines the cursor ([hooks] application-confine-cursor: the game keeps the
//    cursor in its active window's client area): shown, it is moved by its title bar, and a level's
//    load of the hidden game leaves the cursor alone.
// Turned off again (a look at the server's world), the window is shown and activated, the frames
// are rendered and shown and the volumes are the console variables' again, times the volume scale
// (SetVolumeScale); the two patches stay.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class Headless
    {
    public:
        Headless() = delete;

        // False (errorMessage) when a part could not be done.
        static bool Set(bool headless, std::string& errorMessage);
        static bool IsOn() { return on; }
        // Every sound category's volume (music, speech, effects) at scale (0..1) of its console
        // variable's, set as the options' sound page sets them; while headless kept for the next
        // headless off. False when it could not be set now (no sound system yet).
        static bool SetVolumeScale(float scale);
        // At the start of every frame (Application::PumpMessages): the work of a rendered frame a
        // headless one still needs (the cinema panel's lines).
        static void OnFrame();

    private:
        static std::intptr_t __stdcall WindowProcedure(void* window, std::uint32_t message, std::uintptr_t wParam,
                                                       std::intptr_t lParam);
        static int __fastcall InitMedia(std::uintptr_t view, std::uintptr_t unused);
        static void __fastcall RenderOn(std::uintptr_t application, std::uintptr_t unused);
        // void __thiscall ConfineCursor(bool confine), ret 0x4 (the bool pushed as a dword)
        static void __fastcall ConfineCursor(std::uintptr_t application, std::uintptr_t unused, std::uint32_t confine);
        static void SetRendered(bool rendered);
        // int __thiscall Draw(void* context), ret 0x4: the cinema panel's call of [window] draw
        static int __fastcall PanelBaseDraw(std::uintptr_t panelWindow, std::uintptr_t unused, void* context);
        static void UpdateCinemaPanel();

        static inline bool on = false;
        static inline float volumeScale = 1.0f;  // SetVolumeScale's
        static inline bool patched = false;  // the two patches and the sound's hook are in
        static inline void* window = nullptr;
        static inline std::intptr_t originalProcedure = 0;  // WNDPROC
        using InitMediaFunction = int(__fastcall*)(std::uintptr_t view, std::uintptr_t unused);
        static inline InitMediaFunction originalInitMedia = nullptr;
        using RenderOnFunction = void(__fastcall*)(std::uintptr_t application, std::uintptr_t unused);
        static inline RenderOnFunction originalRenderOn = nullptr;
        using ConfineCursorFunction = void(__fastcall*)(std::uintptr_t application, std::uintptr_t unused, std::uint32_t confine);
        static inline ConfineCursorFunction originalConfineCursor = nullptr;
        using DrawFunction = int(__fastcall*)(std::uintptr_t window, std::uintptr_t unused, void* context);
        static inline DrawFunction originalPanelBaseDraw = nullptr;
        static inline bool panelLinesOnly = false;  // UpdateCinemaPanel runs the panel's Draw
        // frames until the look after headless off is logged (DescribeShown; 0: none due)
        static inline int shownReportFrames = 0;
        static constexpr int ShownReportDelay = 180;
        static std::string DescribeShown();
    };
}
