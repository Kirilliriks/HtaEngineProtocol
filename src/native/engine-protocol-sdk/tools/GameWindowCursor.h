// GameWindowCursor.h - optional tool "game-window-cursor", a test aid for games in a window.
//
// Keeps the system cursor inside the game's window while that window is in front. The game
// reads the mouse through DirectInput and draws its own cursor, so in a window (two games on
// one PC) the system cursor wandered off: a click beside the window took the focus away from
// the game. Windows does not keep a cursor confinement (ClipCursor) when another window comes
// to the front, so it is set again when the foreground changes or a window is minimized or
// restored (a WinEvent hook on every process), and when the game's window moves or changes size
// (one on this process: also SetWindowPos from another program, which ends no move/size loop).
// Alt+Tab (or Win) still leaves the game; the confinement ends as soon as another window is in
// front.
//
// The hooks belong to a thread of their own, with its own message loop: Windows hands their
// events to the hooking thread, and the game's thread stops pumping messages while it loads a
// level (one frame of 30 s and more). Hooked there, the other game on the PC lagged for seconds
// at every click while this one loaded.
//
//     Register(std::make_unique<GameWindowCursor>());

#pragma once

#include "tools/EngineTool.h"

#include <windows.h>


class GameWindowCursor : public EngineTool
{
public:
    GameWindowCursor() : EngineTool("game-window-cursor") {}

    bool Start(std::string& errorMessage) override;
    void Stop() override;

protected:
    // Confines the cursor to the game window's client area while it is the foreground window,
    // frees it (if this did confine it) while it is not. Called on the tool's own thread.
    virtual void Update();

private:
    static DWORD WINAPI RunHookThread(void* tool);
    static void CALLBACK OnWindowEvent(HWINEVENTHOOK hook, DWORD event, HWND window, LONG objectId, LONG childId,
                                       DWORD threadId, DWORD time);

    static inline GameWindowCursor* running = nullptr;  // the WinEvent hooks'
    HANDLE hookThread = nullptr;
    DWORD hookThreadId = 0;
    HANDLE hooksReady = nullptr;  // set by the hook thread once its hooks are in place (or failed)
    DWORD hookError = 0;          // the Windows error when a hook could not be set
    bool confining = false;       // (the hook thread's)
};
