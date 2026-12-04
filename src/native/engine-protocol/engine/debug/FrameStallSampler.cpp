// FrameStallSampler.cpp - test aid, ENGINE_PROTOCOL_DEBUG builds only.

#include "engine/debug/FrameStallSampler.h"

#ifdef ENGINE_PROTOCOL_DEBUG

#include "engine/ApplicationHooks.h"
#include "engine/debug/CallStack.h"
#include "logging/Log.h"

#include <array>

namespace Engine
{
    namespace
    {
        constexpr double StallSeconds = 1.0;
        constexpr int MaximumSamplesPerFrame = 6;
        constexpr DWORD WatchMilliseconds = 100;
        constexpr std::size_t StackBytes = 16 * 1024;  // the top of the game thread's stack that is searched
        constexpr std::size_t MaximumCallers = 24;

        std::int64_t ReadCounter()
        {
            LARGE_INTEGER counter;
            QueryPerformanceCounter(&counter);
            return counter.QuadPart;
        }
    }

    bool FrameStallSampler::Start(std::string& errorMessage)
    {
        if (!ApplicationHooks::Install(errorMessage))
        {
            return false;
        }
        const HANDLE watchdog = CreateThread(nullptr, 0, &RunWatchdog, nullptr, 0, nullptr);
        if (watchdog == nullptr)
        {
            errorMessage = "no watchdog thread (Windows error " + std::to_string(GetLastError()) + ")";
            return false;
        }
        CloseHandle(watchdog);  // runs until the process ends
        return true;
    }

    void FrameStallSampler::OnFrameStart()
    {
        if (gameThreadId == 0)
        {
            gameThreadId = GetCurrentThreadId();
        }
        ++frameNumber;
        frameStart = ReadCounter();
    }

    DWORD WINAPI FrameStallSampler::RunWatchdog(void*)
    {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        std::uint32_t sampledFrame = 0;
        int samples = 0;
        double nextSampleSeconds = StallSeconds;
        for (;;)
        {
            Sleep(WatchMilliseconds);
            const std::int64_t start = frameStart;
            const std::uint32_t frame = frameNumber;
            if (start == 0)
            {
                continue;
            }
            if (frame != sampledFrame)
            {
                sampledFrame = frame;
                samples = 0;
                nextSampleSeconds = StallSeconds;
            }
            const double frameSeconds = static_cast<double>(ReadCounter() - start) / frequency.QuadPart;
            if (frameSeconds < nextSampleSeconds || samples >= MaximumSamplesPerFrame)
            {
                continue;
            }
            Sample(frameSeconds);
            ++samples;
            nextSampleSeconds *= 2.0;
        }
    }

    void FrameStallSampler::Sample(double frameSeconds)
    {
        const HANDLE gameThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, gameThreadId);
        if (gameThread == nullptr)
        {
            return;
        }
        // while it is stopped: no allocation, no lock (it may hold one), only copies
        CONTEXT context{};
        context.ContextFlags = CONTEXT_CONTROL;
        static std::array<std::uint32_t, StackBytes / sizeof(std::uint32_t)> stack;  // (watchdog thread only)
        std::size_t stackWords = 0;
        bool sampled = false;
        if (SuspendThread(gameThread) != static_cast<DWORD>(-1))
        {
            if (GetThreadContext(gameThread, &context))
            {
                sampled = true;
                // the stack ends at an unreadable page: read less until it fits
                for (std::size_t bytes = StackBytes; bytes >= 256 && stackWords == 0; bytes /= 2)
                {
                    SIZE_T read = 0;
                    if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(context.Esp), stack.data(),
                                          bytes, &read))
                    {
                        stackWords = read / sizeof(std::uint32_t);
                    }
                }
            }
            ResumeThread(gameThread);
        }
        CloseHandle(gameThread);
        if (!sampled)
        {
            return;
        }

        const std::string callers = CallStack::DescribeCallers({stack.data(), stackWords}, MaximumCallers);
        Log::Write("frame stall: frame {} running for {:.1f} s; game thread at {}{}", static_cast<std::uint32_t>(frameNumber),
                   frameSeconds, CallStack::DescribeAddress(context.Eip), callers);
    }
}

#endif
