// ApplicationFocus.cpp

#include "engine/ApplicationFocus.h"

#include "engine/Renderer.h"
#include "extensions/EventDispatcher.h"

#include <windows.h>

namespace Engine
{
    bool ApplicationFocus::Install(std::string& errorMessage)
    {
        if (originalProcedure != 0)
        {
            return true;
        }
        const auto gameWindow = static_cast<HWND>(Renderer::GetWindow());
        if (gameWindow == nullptr)
        {
            errorMessage = "the game's window is not there yet";
            return false;
        }
        originalProcedure = SetWindowLongPtrA(gameWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&WindowProcedure));
        if (originalProcedure == 0)
        {
            errorMessage = "the game window's procedure cannot be subclassed";
            return false;
        }
        return true;
    }

    std::intptr_t __stdcall ApplicationFocus::WindowProcedure(void* windowHandle, std::uint32_t message,
                                                              std::uintptr_t wParam, std::intptr_t lParam)
    {
        if (message == WM_ACTIVATEAPP)
        {
            EngineProtocolApplicationFocusEvent event{wParam != 0 ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_ApplicationFocus, &event);
        }
        return CallWindowProcA(reinterpret_cast<WNDPROC>(originalProcedure), static_cast<HWND>(windowHandle), message,
                               wParam, lParam);
    }
}
