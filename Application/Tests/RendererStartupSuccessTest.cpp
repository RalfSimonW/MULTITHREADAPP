#include "InputQueue.h"
#include "Renderer.h"
#include "SceneState.h"
#include "Window.h"

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>

int main()
{
    std::atomic<bool> running{ true };
    std::atomic<std::uint64_t> mainResizeRequest{ 0 };
    std::atomic<bool> interactiveResize{ false };
    std::atomic<bool> forceMainResize{ false };
    std::atomic<std::uint64_t> sceneResizeRequest{ 0 };
    std::atomic<bool> rendererReady{ false };

    InputQueue inputQueue;
    SceneState sceneState;

    Window window(
        inputQueue,
        mainResizeRequest,
        interactiveResize,
        forceMainResize,
        running);

    if (!window.Create(GetModuleHandleW(nullptr)))
    {
        std::cerr << "Window::Create failed\n";
        return 1;
    }

    Renderer renderer;

    SceneCommandQueue sceneCommandQueue;

    RendererRunContext context(
        window.Handle(),
        running,
        sceneState,
        inputQueue,
        sceneResizeRequest,
        mainResizeRequest,
        forceMainResize,
        interactiveResize,
#if defined(RENDERER_STARTUP_FAILURE_TESTS)
        false,          // Do not force initialization failure.
        &rendererReady, // Renderer sets this after D3D and ImGui initialize.
#endif
        nullptr,        // Window* window (optional, can be set if needed)
        sceneCommandQueue
    );

    std::thread renderThread(&Renderer::Run, &renderer, context);
    HANDLE renderThreadHandle = renderThread.native_handle();

    bool timedOut = false;
    bool receivedWakeMessage = false;

    // Allow up to 15 seconds for device and ImGui initialization.
    const ULONGLONG startupDeadline = GetTickCount64() + 15'000;

    while (!rendererReady.load(std::memory_order_acquire) &&
        running.load(std::memory_order_acquire))
    {
        const ULONGLONG now = GetTickCount64();

        if (now >= startupDeadline)
        {
            timedOut = true;
            break;
        }

        const DWORD waitResult = MsgWaitForMultipleObjects(
            1,
            &renderThreadHandle,
            FALSE,
            50,
            QS_ALLINPUT);

        if (waitResult == WAIT_OBJECT_0)
        {
            // The renderer exited before becoming ready.
            break;
        }

        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.hwnd == window.Handle() && msg.message == WM_NULL)
            {
                receivedWakeMessage = true;
            }

            if (msg.message != WM_QUIT)
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }

    const bool initialized =
        rendererReady.load(std::memory_order_acquire);

    // Request normal shutdown after successful initialization. Also do this
    // after startup timeout/failure so the renderer can leave its loop.
    running.store(false, std::memory_order_release);

    // Keep the UI thread pumping while the renderer exits and posts WM_NULL.
    const ULONGLONG shutdownDeadline = GetTickCount64() + 10'000;

    while (!receivedWakeMessage)
    {
        const ULONGLONG now = GetTickCount64();

        if (now >= shutdownDeadline)
        {
            timedOut = true;
            break;
        }

        const DWORD waitResult = MsgWaitForMultipleObjects(
            1,
            &renderThreadHandle,
            FALSE,
            50,
            QS_ALLINPUT);

        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.hwnd == window.Handle() && msg.message == WM_NULL)
            {
                receivedWakeMessage = true;
            }

            if (msg.message != WM_QUIT)
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        if (waitResult == WAIT_OBJECT_0 && !receivedWakeMessage)
        {
            // Thread exited without the expected window wake message.
            break;
        }
    }

    const bool rendererExited =
        WaitForSingleObject(renderThreadHandle, 5000) == WAIT_OBJECT_0;

    if (!rendererExited)
    {
        std::cerr << "Renderer thread did not exit within five seconds\n";
        std::quick_exit(EXIT_FAILURE);
    }

    if (renderThread.joinable())
    {
        renderThread.join();
    }

    window.Destroy();

    if (!initialized)
    {
        std::cerr << "Renderer did not initialize successfully\n";
        return 1;
    }

    if (!receivedWakeMessage)
    {
        std::cerr << "UI thread did not receive WM_NULL\n";
        return 1;
    }

    if (timedOut)
    {
        std::cerr << "Renderer startup or shutdown timed out\n";
        return 1;
    }

    std::cout << "Renderer startup/shutdown test passed.\n";
    return 0;
}
