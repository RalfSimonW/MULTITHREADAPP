#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

class InputQueue;

class Window final
{
public:
    explicit Window(InputQueue& inputQueue);

    bool Create(HINSTANCE instance);
    void Show(int showCommand);
    void Destroy();

    HWND Handle() const noexcept { return hwnd_; }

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

};
