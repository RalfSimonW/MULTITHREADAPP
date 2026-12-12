#include "Window.h"

#include "InputQueue.h"

void Window::Show(int showCommand)
{
	if (hwnd_)
	{
		ShowWindow(hwnd_, showCommand);
		UpdateWindow(hwnd_);
	}
}

void Window::QueueInput(InputQueue& inputQueue, UINT message, WPARAM wParam, LPARAM lParam)
{
	InputEvent event{};
	event.message = message;
	event.wParam = wParam;
	event.lParam = lParam;
	event.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
	event.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
	event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;

	inputQueue.Push(event);
}
