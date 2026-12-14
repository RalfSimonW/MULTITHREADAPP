#include "InputQueue.h"
#include "SceneState.h"

#include <cstdlib>
#include <iostream>
#include <memory>

#define CHECK(condition)                                                   \
    do                                                                     \
    {                                                                      \
        if (!(condition))                                                  \
        {                                                                  \
            std::cerr << "CHECK failed: " #condition                       \
                      << " at " << __FILE__ << ':' << __LINE__ << '\n';    \
            std::abort();                                                  \
        }                                                                  \
    } while (false)

// Test InputQueue:
// TakeAll() drains the queue and returns the events as a deque, so test both ordering and that the queue is empty afterward
void TestInputQueue()
{
    InputQueue queue;

    const InputEvent first{
        WM_KEYDOWN,
        static_cast<WPARAM>('A'),
        0,
        true,   // ctrl
        false,  // shift
        false   // alt
    };

    const InputEvent second{
        WM_KEYUP,
        static_cast<WPARAM>('A'),
        0,
        false,
        true,
        false
    };

    queue.Push(first);
    queue.Push(second);

    const auto events = queue.TakeAll();

    CHECK(events.size() == 2);

    CHECK(events[0].message == first.message);
    CHECK(events[0].wParam == first.wParam);
    CHECK(events[0].lParam == first.lParam);
    CHECK(events[0].ctrl == first.ctrl);
    CHECK(events[0].shift == first.shift);
    CHECK(events[0].alt == first.alt);

    CHECK(events[1].message == second.message);
    CHECK(events[1].wParam == second.wParam);
    CHECK(events[1].ctrl == second.ctrl);
    CHECK(events[1].shift == second.shift);

    CHECK(queue.TakeAll().empty());
}

// Test SceneState:
void TestSceneState()
{
    SceneState state;

    // SceneState's constructor should publish an initial snapshot.
    const auto initial = state.Load();
    CHECK(initial != nullptr);

    auto next = std::make_shared<SceneSnapshot>();
    next->angle = 1.25f;

    state.Publish(next);

    const auto loaded = state.Load();
    CHECK(loaded != nullptr);
    CHECK(loaded->angle == 1.25f);

    // The state should now return the snapshot that was published.
    CHECK(loaded == next);
}

// Entry point for the shared-state tests
int main()
{
    TestInputQueue();
    TestSceneState();

    std::cout << "Shared-state tests passed.\n";
    return 0;
}
