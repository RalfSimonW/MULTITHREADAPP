#include "InputQueue.h"

void InputQueue::Push(const InputEvent& event)
{
    std::lock_guard lock(mutex_);
    events_.push_back(event);
}

std::deque<InputEvent> InputQueue::TakeAll()
{
    std::deque<InputEvent> events;
    {
        std::lock_guard lock(mutex_);
        events.swap(events_);
    }
    return events;
}
