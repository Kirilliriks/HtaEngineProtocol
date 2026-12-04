// FrameStallSampler.h - test aid, ENGINE_PROTOCOL_DEBUG builds only.
//
// Finds out where the game hangs when one frame takes seconds (seen with two games on one PC: the
// one in front froze for seconds while the other loaded a level). The message pump hook
// (Application) marks the start of every frame; a watchdog thread looks every 100 ms how long
// the current frame runs. Past StallSeconds, it stops the game thread for a moment, copies its
// registers and the top of its stack, lets it go on, and writes to engine-protocol.log where it
// was: the instruction (module + offset) and the return addresses on its stack (values just
// after a call instruction in a module's code), innermost first. A level's loading is one long
// frame too, so a frame is sampled at 1, 2, 4, 8 ... s, at most MaximumSamplesPerFrame times.

#pragma once

#ifdef ENGINE_PROTOCOL_DEBUG

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <string>

namespace Engine
{
    class FrameStallSampler
    {
    public:
        FrameStallSampler() = delete;

        // Patches the message pump and starts the watchdog. False (and why) when it cannot.
        static bool Start(std::string& errorMessage);

        // A frame starts (game thread, from the message pump hook).
        static void OnFrameStart();

    private:
        static DWORD WINAPI RunWatchdog(void* unused);
        static void Sample(double frameSeconds);

        static inline std::atomic<std::int64_t> frameStart = 0;  // performance counter, 0 before the first frame
        static inline std::atomic<std::uint32_t> frameNumber = 0;
        static inline std::atomic<DWORD> gameThreadId = 0;
    };
}

#endif
