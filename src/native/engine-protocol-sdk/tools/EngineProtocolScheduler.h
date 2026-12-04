// EngineProtocolScheduler.h - runs an extension's code later, on the game thread, at the start of a frame.
//
// An event listener may act right in the event: block it, read and change its data, send, log,
// call the API. A few things must not run inside an engine function, because the engine is in the
// middle of its own work then; they go to the scheduler, which runs them at the start of a frame
// (FrameEvent: before the window messages, the level's update and the drawing):
//  - showing a modal window (ModalWnd): ShowWindow runs the game's whole loop until it is closed,
//    so frames, level ticks and events go on inside the caller;
//  - removing an object the engine is still working on (the vehicle of its own damage event);
//  - loading a level or leaving it for the main menu.
// It also replaces a time checked every frame ("again after 5 s"): RunAfter / RunEvery once, when
// the wait starts, and Cancel when it is not wanted. Post hands code from another thread to
// the game thread.
//
//     EngineProtocolScheduler scheduler;  // one per extension, started with it
//     scheduler.Start();
//     scheduler.RunNextFrame([this] { menu.ShowDialog(); });
//     EngineProtocolScheduler::Handle timeout = scheduler.RunAfter(5.0, [this] { MoveGhost(); });
//     scheduler.Cancel(timeout);
//
// A task may schedule or cancel others, and may show a modal window: the frames inside it run the
// tasks that come due meanwhile. Times are real seconds (steady clock): a paused game, a menu and
// a level's load count too.

#pragma once

#include "listeners/EngineListener.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

class EngineProtocolScheduler : public EngineListener
{
public:
    using Task = std::function<void()>;
    // A scheduled task (0: none). Each is new: a handle never names another task.
    using Handle = std::uint64_t;

    // Registers the frame event. False when it is not available (logged by EngineProtocol): no
    // task ever runs then.
    bool Start();

    // Game thread. At the start of the next frame (never in the frame that schedules it).
    Handle RunNextFrame(Task task);
    // Game thread. At the start of the first frame seconds from now (0: the next frame).
    Handle RunAfter(double seconds, Task task);
    // Game thread. Every seconds, first seconds from now, until cancelled; never more than once
    // in a frame (a long frame does not run it twice), never inside its own run (the frames of a
    // modal window it shows).
    Handle RunEvery(double seconds, Task task);
    // Game thread. The task does not run (again); the handle becomes 0. A finished task, or 0:
    // nothing.
    void Cancel(Handle& handle);
    // Game thread. It waits to run (a repeating one: until cancelled).
    bool IsScheduled(Handle handle) const { return handle != 0 && tasks.contains(handle); }

    // Any thread. At the start of the next frame, on the game thread, in the order posted.
    void Post(Task task);

    // Seconds since Start (steady clock), the time RunAfter and RunEvery count in.
    double Now() const;

    // What every frame does (FrameEvent): the posted tasks, then the due ones. Public for a test.
    void RunFrame();

private:
    struct Entry
    {
        Task task;
        double dueTime = 0.0;
        double interval = 0.0;            // RunEvery's; 0: once
        std::uint64_t notBeforeFrame = 0; // RunNextFrame: not in the frame it was scheduled in
    };

    void OnFrame(const FrameEvent& event);
    Handle Add(Task task, double dueTime, double interval);

    std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
    std::uint64_t frame = 0;     // counts this scheduler's frames
    Handle nextHandle = 1;
    std::map<Handle, Entry> tasks;                       // game thread
    std::set<std::pair<double, Handle>> dueOrder;        // game thread: (due time, handle)
    std::mutex postedMutex;
    std::deque<Task> posted;                             // postedMutex: not taken yet, in the order posted
    std::uint64_t postedCount = 0;                       // postedMutex: every task ever posted
};
