#include "Window.h"

void Window::Show(int showCommand)
{
	if (hwnd_)
	{
		ShowWindow(hwnd_, showCommand);
		UpdateWindow(hwnd_);
	}
}