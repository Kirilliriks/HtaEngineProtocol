// GameWindowCursor.cpp

#include "tools/GameWindowCursor.h"

#include <algorithm>
#include <array>
#include <string>

namespace
{
    // The foreground window if it is this game's (a window of this process), else none.
    HWND FindForegroundGameWindow()
    {
        const HWND foreground = GetForegroundWindow();
        DWORD processId = 0;
        if (foreground == nullptr || GetWindowThreadProcessId(foreground, &processId) == 0 ||
            processId != GetCurrentProcessId() || IsIconic(foreground))
        {
            return nullptr;
        }
        return foreground;
    }

    // The window's client area (what the game draws) in screen coordinates.
    bool GetClientAreaOnScreen(HWND window, RECT& area)
    {
        POINT topLeft{0, 0};
        RECT client;
        if (!GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0 ||
            !ClientToScreen(window, &topLeft))
        {
            return false;
        }
        area = {topLeft.x, topLeft.y, topLeft.x + client.right, topLeft.y + client.bottom};
        return true;
    }
}

bool GameWindowCursor::Start(std::string& errorMessage)
{
    running = this;
    hooksReady = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    hookThread = hooksReady != nullptr ? CreateThread(nullptr, 0, &RunHookThread, this, 0, &hookThreadId) : nullptr;
    if (hookThread == nullptr)
    {
        errorMessage = "no thread for the window event hooks (Windows error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    WaitForSingleObject(hooksReady, INFINITE);
    if (hookError != 0)
    {
        errorMessage = "window event hooks not set (Windows error " + std::to_string(hookError) + ")";
        return false;
    }
    return true;
}

void GameWindowCursor::Stop()
{
    EngineTool::Stop();
    if (hookThread != nullptr)
    {
        PostThreadMessageW(hookThreadId, WM_QUIT, 0, 0);
        // until it has ended: it uses this tool, and this DLL's code, to its last instruction. Stop runs on the
        // game's thread outside the loader lock (EngineProtocol stops the extensions in the game's exit routine,
        // not in a DllMain), so the thread can end.
        WaitForSingleObject(hookThread, INFINITE);
        CloseHandle(hookThread);
        hookThread = nullptr;
    }
    if (hooksReady != nullptr)
    {
        CloseHandle(hooksReady);
        hooksReady = nullptr;
    }
    if (running == this)
    {
        running = nullptr;
    }
}

// The hook thread: sets the hooks, answers their events until Stop, then removes them and frees
// the cursor.
DWORD WINAPI GameWindowCursor::RunHookThread(void* parameter)
{
    GameWindowCursor& tool = *static_cast<GameWindowCursor*>(parameter);
    MSG message;
    PeekMessageW(&message, nullptr, WM_USER, WM_USER, PM_NOREMOVE);  // the thread's message queue, for Stop's WM_QUIT

    // only the events that change where the cursor may go (a click raises others: capture, menus)
    const std::array<HWINEVENTHOOK, 3> hooks = {
        // another window in front, a window minimized or restored - of any process
        SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, &OnWindowEvent, 0, 0,
                        WINEVENT_OUTOFCONTEXT),
        SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, nullptr, &OnWindowEvent, 0, 0,
                        WINEVENT_OUTOFCONTEXT),
        // this process's windows moved or resized, also by another program
        SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr, &OnWindowEvent,
                        GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT),
    };
    if (std::ranges::find(hooks, nullptr) != hooks.end())
    {
        const DWORD error = GetLastError();
        tool.hookError = error != 0 ? error : ERROR_GEN_FAILURE;
    }
    else
    {
        tool.Update();
    }
    const bool hooked = tool.hookError == 0;
    SetEvent(tool.hooksReady);

    while (hooked && GetMessageW(&message, nullptr, 0, 0) > 0)
    {
        DispatchMessageW(&message);
    }
    for (const HWINEVENTHOOK hook : hooks)
    {
        if (hook != nullptr)
        {
            UnhookWinEvent(hook);
        }
    }
    if (tool.confining)
    {
        ClipCursor(nullptr);
        tool.confining = false;
    }
    return 0;
}

void GameWindowCursor::Update()
{
    RECT area;
    const HWND window = FindForegroundGameWindow();
    if (window != nullptr && GetClientAreaOnScreen(window, area))
    {
        RECT current;
        if (!confining || !GetClipCursor(&current) || !EqualRect(&current, &area))
        {
            confining = ClipCursor(&area) != FALSE;
        }
    }
    else if (confining)
    {
        ClipCursor(nullptr);
        confining = false;
    }
}

void CALLBACK GameWindowCursor::OnWindowEvent(HWINEVENTHOOK, DWORD event, HWND, LONG objectId, LONG, DWORD, DWORD)
{
    // location changes come for every object of the process (the caret, scroll bars ...)
    if (running != nullptr && (event != EVENT_OBJECT_LOCATIONCHANGE || objectId == OBJID_WINDOW))
    {
        running->Update();
    }
}
