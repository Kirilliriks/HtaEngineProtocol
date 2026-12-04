// EngineProtocolScheduler.cpp

#include "tools/EngineProtocolScheduler.h"

#include <algorithm>

bool EngineProtocolScheduler::Start()
{
    startTime = std::chrono::steady_clock::now();
    return RegisterListener<&EngineProtocolScheduler::OnFrame>();
}

double EngineProtocolScheduler::Now() const
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
}

EngineProtocolScheduler::Handle EngineProtocolScheduler::RunNextFrame(Task task)
{
    return Add(std::move(task), Now(), 0.0);
}

EngineProtocolScheduler::Handle EngineProtocolScheduler::RunAfter(double seconds, Task task)
{
    return Add(std::move(task), Now() + std::max(seconds, 0.0), 0.0);
}

EngineProtocolScheduler::Handle EngineProtocolScheduler::RunEvery(double seconds, Task task)
{
    return Add(std::move(task), Now() + std::max(seconds, 0.0), std::max(seconds, 0.0));
}

EngineProtocolScheduler::Handle EngineProtocolScheduler::Add(Task task, double dueTime, double interval)
{
    const Handle handle = nextHandle++;
    tasks.emplace(handle, Entry{std::move(task), dueTime, interval, frame + 1});
    dueOrder.emplace(dueTime, handle);
    return handle;
}

void EngineProtocolScheduler::Cancel(Handle& handle)
{
    if (const auto entry = tasks.find(handle); entry != tasks.end())
    {
        dueOrder.erase({entry->second.dueTime, handle});
        tasks.erase(entry);
    }
    handle = 0;
}

void EngineProtocolScheduler::Post(Task task)
{
    const std::lock_guard lock(postedMutex);
    posted.push_back(std::move(task));
    ++postedCount;
}

void EngineProtocolScheduler::OnFrame([[maybe_unused]] const FrameEvent& event)
{
    RunFrame();
}

// One task is taken out at a time, just before it runs: a task may schedule, cancel or show a
// modal window, whose frames come here again (nested) and run the rest - the posted ones in their
// order, the due ones by their time - as they would have run here.
void EngineProtocolScheduler::RunFrame()
{
    const std::uint64_t thisFrame = ++frame;
    std::uint64_t postedBefore = 0;  // the tasks posted before this frame: one posted meanwhile waits for the next
    {
        const std::lock_guard lock(postedMutex);
        postedBefore = postedCount;
    }
    for (;;)
    {
        Task task;
        {
            const std::lock_guard lock(postedMutex);
            if (postedCount - posted.size() >= postedBefore)
            {
                break;  // every one posted before this frame has been taken (here or by a nested frame)
            }
            task = std::move(posted.front());
            posted.pop_front();
        }
        task();
    }
    for (;;)
    {
        const double now = Now();
        // skipped: one scheduled in this frame (by a task of an outer frame)
        const auto next = std::find_if(dueOrder.begin(), dueOrder.end(), [&](const auto& due) {
            return due.first > now || tasks.at(due.second).notBeforeFrame <= thisFrame;
        });
        if (next == dueOrder.end() || next->first > now)
        {
            break;
        }
        const Handle handle = next->second;
        dueOrder.erase(next);
        const auto entry = tasks.find(handle);
        Task task = std::move(entry->second.task);
        if (entry->second.interval <= 0.0)
        {
            tasks.erase(entry);
            task();
            continue;
        }
        // repeating: out of the due order while it runs, so the frames of a modal window it shows do
        // not run it inside itself; it may cancel itself meanwhile
        task();
        if (const auto again = tasks.find(handle); again != tasks.end())
        {
            // due an interval after this run started, not before the next frame (a long frame does
            // not make it run twice)
            again->second.task = std::move(task);
            again->second.dueTime = now + again->second.interval;
            again->second.notBeforeFrame = frame + 1;
            dueOrder.emplace(again->second.dueTime, handle);
        }
    }
}
