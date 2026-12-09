// Headless.cpp

#include "engine/Headless.h"

#include "protocol/Protocol.h"
#include "engine/GameMemory.h"
#include "core/ConsoleVariables.h"
#include "truxx/game/CMiracle3d.h"
#include "engine/ApplicationHooks.h"
#include "engine/InputPlugin.h"
#include "engine/Renderer.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineWindow.h"
#include "objects/EngineMemory.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace Engine
{
    namespace
    {
        using SetVolumeFunction = void(__fastcall*)(std::uintptr_t system, std::uintptr_t unused, int category, int volume);
        using SetMusicVolumeFunction = void(__fastcall*)(std::uintptr_t system, std::uintptr_t unused, int volume);

        // The game's volumes as the options' sound page sets them ([sound]): each category's
        // SetVolume while its enable variable is on, the console variable's value times scale (0:
        // silent); the console variables themselves are left alone. False without a sound system.
        bool SetSoundVolumes(float scale)
        {
            const Protocol& data = Protocol::Get();
            const Protocol::Sound& sound = data.sound;
            const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
            const auto system = application != nullptr ? reinterpret_cast<std::uintptr_t>(application->soundSystem) : 0;
            if (system == 0 || !GameMemory::ReadConsoleVariable(hta::ConsoleVariables::MusEnable).has_value() ||
                sound.setVolumeFunction == 0)
            {
                return false;
            }
            const auto read = [](std::uint32_t entry) { return GameMemory::ReadConsoleVariable(entry).value_or(0.0f); };
            struct Category
            {
                int id;
                std::uint32_t enable;
                std::uint32_t volume;
            };
            const Category categories[] = {
                {0, hta::ConsoleVariables::MusEnable, hta::ConsoleVariables::MusVolume},
                {1, hta::ConsoleVariables::SndEnable, hta::ConsoleVariables::SpeechVolume},
                {2, hta::ConsoleVariables::SndEnable, hta::ConsoleVariables::EffectsVolume}};
            const auto table = EngineMemory::Read<std::uintptr_t>(system);
            for (const Category& category : categories)
            {
                if (read(category.enable) <= 0)
                {
                    continue;  // as the options' page: no category that is off
                }
                const int volume = static_cast<int>(std::lround(read(category.volume) * scale));
                EngineMemory::Read<SetVolumeFunction>(table + sound.setVolumeFunction)(system, 0, category.id, volume);
                if (category.id == 0 && sound.setMusicVolumeFunction != 0)
                {
                    EngineMemory::Read<SetMusicVolumeFunction>(table + sound.setMusicVolumeFunction)(system, 0, volume);
                }
            }
            return true;
        }
    }

    bool Headless::Set(bool headless, std::string& errorMessage)
    {
        if (!Renderer::Install(errorMessage) || !InputPlugin::Install(errorMessage))
        {
            return false;
        }
        const auto gameWindow = static_cast<HWND>(Renderer::GetWindow());
        if (gameWindow == nullptr)
        {
            errorMessage = "the game's window is not known (no Direct3D device yet)";
            return false;
        }
        if (headless && !patched)
        {
            if (!ApplicationHooks::ApplyTestPatch("pump-never-wait") || !ApplicationHooks::ApplyTestPatch("run-update-inactive"))
            {
                errorMessage = "the game cannot run as with an active window (pump-never-wait, run-update-inactive)";
                return false;
            }
            // a hidden, inactive process is a background one: Windows throttles its speed and its
            // timers (the game's frames took seconds); this process alone, until it ends
            PROCESS_POWER_THROTTLING_STATE throttling{};
            throttling.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
            throttling.ControlMask =
                PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
            throttling.StateMask = 0;  // both off
            if (!SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &throttling, sizeof(throttling)))
            {
                Log::Write("headless: the background throttling stays (SetProcessInformation, error {})", GetLastError());
            }
            // the game sets its first volumes after the extensions start: silent right after
            if (!CodePatcher::Install(Protocol::Get().hooks.initMedia, &InitMedia, originalInitMedia, errorMessage) ||
                !CodePatcher::Install(Protocol::Get().hooks.applicationRenderOn, &RenderOn, originalRenderOn, errorMessage))
            {
                return false;
            }
            // the cinema panel's lines in frames that are not rendered (OnFrame, from the frame's start)
            if (std::string panelError;
                !CodePatcher::InstallCall(Protocol::Get().hooks.cinemaPanelBaseDrawCall, &PanelBaseDraw,
                                          originalPanelBaseDraw, panelError) ||
                !ApplicationHooks::Install(panelError))
            {
                Log::Write("headless: a cutscene's voiced lines wait until the window is shown ({})", panelError);
            }
            // an animated model steps only when the renderer drew it the frame before: none here. Boss arms wait for
            // their animations' frames ([hooks] animated-node-drawn-check), so every model steps as if seen
            static constexpr std::array<std::byte, 8> AnimateUndrawn{std::byte{0x39}, std::byte{0x8E}, std::byte{0x78},
                                                                     std::byte{0x01}, std::byte{0x00}, std::byte{0x00},
                                                                     std::byte{0xEB}, std::byte{0x0A}};
            if (std::string animationError;
                !CodePatcher::Replace(Protocol::Get().hooks.animatedNodeDrawnCheck, AnimateUndrawn, animationError))
            {
                Log::Write("headless: the models' animations stand still until the window is shown ({})", animationError);
            }
            if (std::string cursorError; !CodePatcher::Install(Protocol::Get().hooks.applicationConfineCursor,
                                                                &ConfineCursor, originalConfineCursor, cursorError))
            {
                Log::Write("headless: the shown window keeps the cursor in it and cannot be moved ({})", cursorError);
            }
            patched = true;
        }
        if (window == nullptr)
        {
            window = gameWindow;
            originalProcedure =
                SetWindowLongPtrA(gameWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&WindowProcedure));
        }
        on = headless;
        SetRendered(!headless);
        Renderer::SetPresentSkipped(headless);
        InputPlugin::SetUpdateSkipped(headless);
        const LONG_PTR style = GetWindowLongPtrA(gameWindow, GWL_EXSTYLE);
        constexpr LONG_PTR HiddenStyle = WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;  // no focus, no taskbar button
        SetWindowLongPtrA(gameWindow, GWL_EXSTYLE, headless ? (style | HiddenStyle) & ~WS_EX_APPWINDOW : style & ~HiddenStyle);
        ShowWindow(gameWindow, headless ? SW_HIDE : SW_SHOW);
        if (!headless)
        {
            SetForegroundWindow(gameWindow);
        }
        const bool soundSet = SetSoundVolumes(headless ? 0.0f : volumeScale);
        Log::Write("headless {}: the window {}, frames {}, input {}, sound {}", headless ? "on" : "off",
                   headless ? "hidden" : "shown", headless ? "not rendered" : "rendered and shown", headless ? "not read" : "read",
                   headless ? (soundSet ? "silent" : "silent once the game sets its first volumes")
                            : (soundSet ? "at the game's volumes" : "unchanged (no sound system)"));
        if (!headless)
        {
            // what a look at the world gets: now, and once its frames ran a while (OnFrame)
            Renderer::CountPresents();
            shownReportFrames = ShownReportDelay;
            Log::Write("headless off: {}", DescribeShown());
        }
        return true;
    }

    // The shown window's state for the log: its client size, visibility and focus, the frame's
    // render switch, the renderer's frames and device.
    std::string Headless::DescribeShown()
    {
        const auto handle = static_cast<HWND>(window != nullptr ? window : Renderer::GetWindow());
        RECT client{};
        const bool sized = handle != nullptr && GetClientRect(handle, &client);
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        const int renderEnabled = application != nullptr ? application->renderEnabled : -1;
        // the player's camera: the driving camera's update moves it ([game] update-driving-camera)
        std::string camera = "unknown";
        if (application != nullptr)
        {
            const float* const at = application->cameraPosition;
            const float* const lookAt = application->cameraLookAt;
            camera = std::format("at ({:.1f}, {:.1f}, {:.1f}) looking at ({:.1f}, {:.1f}, {:.1f}), mode {}", at[0], at[1],
                                 at[2], lookAt[0], lookAt[1], lookAt[2], application->cameraMode);
        }
        return std::format("the window {}{}{}{}, the frame's render {}, the camera {}; {}",
                           sized ? std::format("{}x{}", client.right - client.left, client.bottom - client.top) : "unknown",
                           handle != nullptr && IsWindowVisible(handle) ? " visible" : " not visible",
                           handle != nullptr && IsIconic(handle) ? ", minimized" : "",
                           handle != nullptr && GetForegroundWindow() == handle ? ", in front" : ", behind another",
                           renderEnabled == 1 ? "on" : renderEnabled == 0 ? "OFF" : "unknown", camera,
                           Renderer::DescribeState());
    }

    void Headless::OnFrame()
    {
        if (on)
        {
            UpdateCinemaPanel();
        }
        else if (shownReportFrames > 0 && --shownReportFrames == 0)
        {
            Log::Write("headless off {} frames ago: {}", ShownReportDelay, DescribeShown());
        }
    }

    // As the interface's draw runs a shown panel's Draw: its lines' timing, without the drawing.
    void Headless::UpdateCinemaPanel()
    {
        const Protocol::CinemaPanel& data = Protocol::Get().cinemaPanel;
        if (originalPanelBaseDraw == nullptr || data.find == 0 || data.draw == 0)
        {
            return;
        }
        using FindFunction = std::uintptr_t (*)();
        const std::uintptr_t panel = reinterpret_cast<FindFunction>(data.find)();
        if (panel == 0 || !EngineWindow::At(panel)->IsShown())
        {
            return;
        }
        panelLinesOnly = true;
        reinterpret_cast<DrawFunction>(data.draw)(panel, 0, nullptr);
        panelLinesOnly = false;
    }

    int __fastcall Headless::PanelBaseDraw(std::uintptr_t panelWindow, std::uintptr_t unused, void* context)
    {
        return panelLinesOnly ? 1 : originalPanelBaseDraw(panelWindow, unused, context);
    }

    int __fastcall Headless::InitMedia(std::uintptr_t view, std::uintptr_t unused)
    {
        const int result = originalInitMedia(view, unused);
        if (on && SetSoundVolumes(0.0f))
        {
            Log::Write("headless: the game's first volumes set, silent");
        }
        return result;
    }

    bool Headless::SetVolumeScale(float scale)
    {
        volumeScale = std::clamp(scale, 0.0f, 1.0f);
        return on || SetSoundVolumes(volumeScale);
    }

    void Headless::SetRendered(bool rendered)
    {
        if (hta::CMiracle3d* const application = hta::CMiracle3d::Instance())
        {
            application->renderEnabled = rendered ? 1 : 0;
        }
    }

    // The game turns the render on on its way to the main menu: a headless game's stays off.
    void __fastcall Headless::RenderOn(std::uintptr_t application, std::uintptr_t unused)
    {
        if (!on)
        {
            originalRenderOn(application, unused);
        }
    }

    // The game confines the cursor to its active window's client area (setting clipCursorWithinRenderWnd), so
    // the window cannot be moved by its title bar. A dedicated server's window is only looked at, shown or not,
    // and the server shares data\config.cfg with the player's game, so the call is skipped here, not the setting
    // changed. Freeing the cursor (confine 0) still runs.
    void __fastcall Headless::ConfineCursor(std::uintptr_t application, std::uintptr_t unused, std::uint32_t confine)
    {
        if ((confine & 0xFF) == 0)  // a bool argument: only its low byte counts
        {
            originalConfineCursor(application, unused, confine);
        }
    }

    // While headless, every position change of the window leaves it hidden and inactive (the game
    // shows and activates its window itself, e.g. after its device's setup).
    std::intptr_t __stdcall Headless::WindowProcedure(void* windowHandle, std::uint32_t message, std::uintptr_t wParam,
                                                      std::intptr_t lParam)
    {
        if (on && message == WM_WINDOWPOSCHANGING && lParam != 0)
        {
            auto* const position = reinterpret_cast<WINDOWPOS*>(lParam);
            position->flags = (position->flags & ~SWP_SHOWWINDOW) | SWP_NOACTIVATE;
        }
        return CallWindowProcA(reinterpret_cast<WNDPROC>(originalProcedure), static_cast<HWND>(windowHandle), message,
                               wParam, lParam);
    }
}
