// FramePacing.h - optional tool "frame-pacing", a test aid for two games on one PC.
//
// The game's run loop pumps the window messages at the start of every frame (FrameEvent), then
// updates and draws the world as fast as it can. Two games on one PC (the co-op test setup)
// fight over the CPU and GPU: the focused one runs uncapped and Windows favours it, so the one
// in the background gets a frame now and then. This tool:
//  - counts every frame; every 10 s the frame rate, the longest frame and whether the window
//    was in the foreground go to the log (also in menus and while loading);
//  - with a frame rate limit, starts each frame no earlier than 1/limit s after the previous
//    one, but only while a level runs (the previous frame updated it: LevelTickEvent), never
//    while loading, where the game works in many short frames and a limit makes it crawl;
//  - switches Windows' background throttling (EcoQoS, coarse timers) off for the process and
//    sets the timer resolution to 1 ms.
//
//     Register(std::make_unique<FramePacing>(60));  // 0: no limit, frames only counted

#pragma once

#include "tools/EngineTool.h"

#include <cstdint>

class FramePacing : public EngineTool
{
public:
    explicit FramePacing(int framesPerSecond) : EngineTool("frame-pacing"), framesPerSecond(framesPerSecond) {}

    bool Start(std::string& errorMessage) override;
    void Stop() override;

private:
    void OnFrame(const FrameEvent& event);
    void OnLevelTick(const LevelTickEvent& event);
    void WaitForFrameTime();
    void CountFrame(std::int64_t frameStart);
    static void KeepFullSpeedInBackground();

    int framesPerSecond = 0;
    std::int64_t counterFrequency = 0;  // QueryPerformanceCounter ticks per second
    std::int64_t frameTicks = 0;        // ticks per frame; 0 = no limit
    std::int64_t nextFrameStart = 0;
    bool levelUpdated = false;  // a LevelTickEvent since the last frame started
    bool levelRunning = false;  // the previous frame updated the level
    bool timerResolutionSet = false;  // Start's timeBeginPeriod, which Stop ends

    // statistics of the current log period (game thread only)
    std::int64_t periodStart = 0;
    std::int64_t lastFrameStart = 0;
    std::int64_t longestFrameTicks = 0;
    unsigned periodFrames = 0;
    unsigned foregroundFrames = 0;
};
