// FramePacing.cpp

#include "tools/FramePacing.h"

#include "logging/Log.h"

#include <windows.h>
#include <timeapi.h>

#include <algorithm>
#include <string>
#include <utility>

namespace
{
    // Process power throttling (Windows 10 1709+), declared here: older SDKs do not have it.
    constexpr int ProcessPowerThrottlingInformationClass = 4;  // PROCESS_INFORMATION_CLASS ProcessPowerThrottling
    constexpr ULONG PowerThrottlingCurrentVersion = 1;
    constexpr ULONG PowerThrottlingExecutionSpeed = 0x1;
    constexpr ULONG PowerThrottlingIgnoreTimerResolution = 0x4;

    struct ProcessPowerThrottlingState
    {
        ULONG version;
        ULONG controlMask;
        ULONG stateMask;
    };

    using SetProcessInformationFunction = BOOL(WINAPI*)(HANDLE process, int informationClass, void* information,
                                                         DWORD size);

    constexpr DWORD TimerResolutionMilliseconds = 1;
    constexpr std::int64_t LogPeriodSeconds = 10;

    std::int64_t ReadCounter()
    {
        LARGE_INTEGER counter;
        QueryPerformanceCounter(&counter);
        return counter.QuadPart;
    }

    bool IsInForeground()
    {
        DWORD processId = 0;
        const HWND foreground = GetForegroundWindow();
        return foreground != nullptr && GetWindowThreadProcessId(foreground, &processId) != 0 &&
               processId == GetCurrentProcessId();
    }
}

bool FramePacing::Start(std::string& errorMessage)
{
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    counterFrequency = frequency.QuadPart;
    frameTicks = framesPerSecond > 0 ? counterFrequency / framesPerSecond : 0;
    if (!RegisterListener<&FramePacing::OnFrame>())
    {
        errorMessage = "no frame event in this game build";
        return false;
    }
    RegisterListener<&FramePacing::OnLevelTick>();
    timerResolutionSet = timeBeginPeriod(TimerResolutionMilliseconds) == TIMERR_NOERROR;  // precise Sleep for the wait
    KeepFullSpeedInBackground();
    Log::Write("frame pacing: {}; frame rate logged every {} s",
               framesPerSecond > 0 ? "at most " + std::to_string(framesPerSecond) + " frames per second" : "no limit",
               LogPeriodSeconds);
    return true;
}

void FramePacing::Stop()
{
    EngineTool::Stop();
    if (std::exchange(timerResolutionSet, false))
    {
        timeEndPeriod(TimerResolutionMilliseconds);  // each timeBeginPeriod needs its own end
    }
}

void FramePacing::OnLevelTick(const LevelTickEvent&)
{
    levelUpdated = true;
}

// The start of every frame (game thread).
void FramePacing::OnFrame(const FrameEvent&)
{
    levelRunning = std::exchange(levelUpdated, false);
    WaitForFrameTime();
    CountFrame(ReadCounter());
}

// Waits until the frame's start time: sleeps most of it, then yields the last moment (Sleep is
// only accurate to about a millisecond).
void FramePacing::WaitForFrameTime()
{
    if (frameTicks == 0)
    {
        return;
    }
    std::int64_t now = ReadCounter();
    if (!levelRunning)
    {
        nextFrameStart = 0;  // loading: no limit
        return;
    }
    if (nextFrameStart == 0 || now - nextFrameStart > frameTicks)
    {
        nextFrameStart = now;  // first frame, or far behind (loading, a hitch): no catching up
    }
    const std::int64_t sleepMarginTicks = counterFrequency * 2 / 1000;  // 2 ms
    while (nextFrameStart - now > sleepMarginTicks)
    {
        const std::int64_t remainingMilliseconds = (nextFrameStart - now - sleepMarginTicks) * 1000 / counterFrequency;
        Sleep(static_cast<DWORD>(std::max<std::int64_t>(remainingMilliseconds, 1)));
        now = ReadCounter();
    }
    while (now < nextFrameStart)
    {
        Sleep(0);
        now = ReadCounter();
    }
    nextFrameStart += frameTicks;
}

void FramePacing::CountFrame(std::int64_t frameStart)
{
    if (periodStart == 0)
    {
        periodStart = frameStart;
    }
    if (lastFrameStart != 0)
    {
        longestFrameTicks = std::max(longestFrameTicks, frameStart - lastFrameStart);
    }
    lastFrameStart = frameStart;
    ++periodFrames;
    if (IsInForeground())
    {
        ++foregroundFrames;
    }

    const std::int64_t periodTicks = frameStart - periodStart;
    if (periodTicks < LogPeriodSeconds * counterFrequency)
    {
        return;
    }
    const double seconds = static_cast<double>(periodTicks) / counterFrequency;
    Log::Write("frames: {:.1f}/s, longest {:.0f} ms, in the foreground {:.0f}% of the frames{}",
               periodFrames / seconds, longestFrameTicks * 1000.0 / counterFrequency,
               periodFrames > 0 ? foregroundFrames * 100.0 / periodFrames : 0.0,
               frameTicks == 0 ? "" : levelRunning ? ", limited" : ", not limited (loading)");
    periodStart = frameStart;
    longestFrameTicks = 0;
    periodFrames = 0;
    foregroundFrames = 0;
}

// Windows slows down processes whose windows are in the background (EcoQoS: lower clock, and
// timer resolution requests ignored): not for this one.
void FramePacing::KeepFullSpeedInBackground()
{
    const HMODULE kernel = GetModuleHandleW(L"kernel32.dll");
    const auto setProcessInformation = kernel != nullptr
        ? reinterpret_cast<SetProcessInformationFunction>(
              reinterpret_cast<void*>(GetProcAddress(kernel, "SetProcessInformation")))
        : nullptr;
    if (setProcessInformation == nullptr)
    {
        return;  // older Windows: no such throttling
    }
    ProcessPowerThrottlingState state{PowerThrottlingCurrentVersion,
                                      PowerThrottlingExecutionSpeed | PowerThrottlingIgnoreTimerResolution, 0};
    setProcessInformation(GetCurrentProcess(), ProcessPowerThrottlingInformationClass, &state, sizeof(state));
}
