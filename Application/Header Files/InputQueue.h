#pragma once

#include <windows.h>
#include <deque>
#include <mutex>

struct InputEvent
{
    UINT message = 0;
    WPARAM wParam = 0;
    LPARAM lParam = 0;
    bool ctrl = false;
    bool shift = false;
    bool alt = false;
};

class InputQueue final
{
public:
    void Push(const InputEvent& event);
    std::deque<InputEvent> TakeAll();

private:
    std::mutex mutex_;
    std::deque<InputEvent> events_;
};
