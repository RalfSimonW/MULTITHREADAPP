#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <atomic>
#include <cstdint>

class InputQueue;

class Window final
{
public:
    explicit Window(InputQueue& inputQueue, std::atomic<uint64_t>& mainResizeRequest,
        std::atomic<bool>& interactiveResize, std::atomic<bool>& forceMainResize, std::atomic<bool>& running);

    bool Create(HINSTANCE instance);
    void Show(int showCommand);
    void Destroy();

    HWND Handle() const noexcept { return hwnd_; }

    void PublishRequestedCursor(int cursor) noexcept;
    int RequestedCursor() const noexcept;

private:
    static LRESULT CALLBACK StaticWndProc(
        HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    LRESULT HandleMessage(
        HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);

    static void QueueInput(
        InputQueue& inputQueue,
        UINT message,
        WPARAM wParam,
        LPARAM lParam);

    static float DpiScale(HWND hwnd);

    static constexpr wchar_t ClassName[] =
        L"ImGuiD3D11ThreeThreadSample";

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    bool classRegistered_ = false;
    
    InputQueue& inputQueue_;

    std::atomic<bool>& running_;

    std::atomic<uint64_t>& mainResizeRequest_;

    std::atomic<bool>& interactiveResize_;
    std::atomic<bool>& forceMainResize_;

    std::atomic<int> requestedCursor_{ 0 };
};
