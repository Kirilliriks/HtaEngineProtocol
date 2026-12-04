// ApplicationFocus.h
//
// The game window's activation (WM_ACTIVATEAPP: alt-tab, minimize, a click on another window and
// back): ApplicationFocusEvent { active }. While its window is not active the game stops: its message
// pump waits in GetMessageA and the run loop skips the update ([application] application-active), so
// nothing of an extension runs until the window is active again; the event comes as the window loses
// the activation, before the pump waits. The window's procedure is subclassed (SetWindowLongPtrA), as
// Headless does, once an extension listens.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class ApplicationFocus
    {
    public:
        ApplicationFocus() = delete;

        // False (errorMessage) when the game's window is not there yet.
        static bool Install(std::string& errorMessage);

    private:
        static std::intptr_t __stdcall WindowProcedure(void* window, std::uint32_t message, std::uintptr_t wParam,
                                                       std::intptr_t lParam);

        static inline std::intptr_t originalProcedure = 0;
    };
}
