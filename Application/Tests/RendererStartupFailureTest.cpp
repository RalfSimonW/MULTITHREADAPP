#include "InputQueue.h"
#include "Renderer.h"
#include "SceneState.h"
#include "SceneCommandQueue.h"
#include "Window.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

namespace
{
    bool Check(bool condition, const char* message)
    {
        if (!condition)
        {
            std::cerr << "FAILED: " << message << '\n';
            return false;
        }

        return true;
    }
}

int main()
{
    std::atomic<bool> running{ true };
    std::atomic<std::uint64_t> mainResizeRequest{ 0 };
    std::atomic<bool> interactiveResize{ false };
    std::atomic<bool> forceMainResize{ false };
    std::atomic<std::uint64_t> sceneResizeRequest{ 0 };

    InputQueue inputQueue;
    SceneState sceneState;
    SceneCommandQueue sceneCommandQueue;

    // Window must be created on this thread: this is the test's UI thread.
    Window window(
        inputQueue,
        mainResizeRequest,
        interactiveResize,
        forceMainResize,
        running);

    if (!Check(
        window.Create(GetModuleHandleW(nullptr)),
        "Window::Create failed"))
    {
        return 1;
    }

    Renderer renderer;

    RendererRunContext context{
        window.Handle(),
        running,
        sceneState,
        inputQueue,
        sceneResizeRequest,
        mainResizeRequest,
        forceMainResize,
        interactiveResize,
        true, // forceInitializationFailureForTest
		nullptr, // rendererReadyForTest
        nullptr, // Window* window (optional, can be set if needed)
		sceneCommandQueue
    };

    std::thread renderThread(&Renderer::Run, &renderer, context);
    HANDLE renderThreadHandle = renderThread.native_handle();

    bool receivedWakeMessage = false;
    const ULONGLONG deadline = GetTickCount64() + 5000;

    while (!receivedWakeMessage)
    {
        const ULONGLONG now = GetTickCount64();

        if (now >= deadline)
        {
            break;
        }

        const DWORD timeoutMs = static_cast<DWORD>(deadline - now);

        const DWORD waitResult = MsgWaitForMultipleObjects(
            1,
            &renderThreadHandle,
            FALSE,
            timeoutMs,
            QS_ALLINPUT);

        if (waitResult == WAIT_TIMEOUT)
        {
            break;
        }

        if (waitResult == WAIT_OBJECT_0)
        {
            // Render thread exited. Check queued messages for its WM_NULL.
        }
        else if (waitResult != WAIT_OBJECT_0 + 1)
        {
            break;
        }

        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.hwnd == window.Handle() && msg.message == WM_NULL)
            {
                receivedWakeMessage = true;
            }

            if (msg.message == WM_QUIT)
            {
                break;
            }

            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (waitResult == WAIT_OBJECT_0 && !receivedWakeMessage)
        {
            // The thread exited, so no further render-thread wake is possible.
            break;
        }
    }

    const bool timedOut = !receivedWakeMessage;

    if (timedOut)
    {
        // Prevent a failed test from joining a renderer that is still running.
        running.store(false, std::memory_order_release);

        // Wake any UI/message wait during cleanup. Do not count this as the
        // renderer's wake message; timedOut remains true.
        PostMessageW(window.Handle(), WM_NULL, 0, 0);
    }

    const bool rendererStopped =
        !running.load(std::memory_order_acquire);

    // The timeout ensures a broken wake path cannot leave this test waiting
    // indefinitely. The forced-failure path should already have exited.
    if (renderThread.joinable())
    {
        renderThread.join();
    }

    window.Destroy();

    const bool passed =
        !timedOut &&
        Check(rendererStopped, "renderer did not clear the running flag") &&
        Check(receivedWakeMessage, "UI thread did not receive WM_NULL");

    if (!passed)
    {
        return 1;
    }

    std::cout << "Renderer startup-failure test passed.\n";
    return 0;
}
