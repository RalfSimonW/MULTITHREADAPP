#include "Window.h"

#include "InputQueue.h"

Window::Window(InputQueue& inputQueue, std::atomic<uint64_t>& mainResizeRequest,
	std::atomic<bool>& interactiveResize, std::atomic<bool>& forceMainResize, std::atomic<bool>& running)
	: inputQueue_(inputQueue), mainResizeRequest_(mainResizeRequest),
	interactiveResize_(interactiveResize), forceMainResize_(forceMainResize), running_(running)
{
}

bool Window::Create(HINSTANCE instance)
{
	instance_ = instance;

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.hInstance = instance_;
	wc.lpfnWndProc = StaticWndProc; // Keep the existing procedure for this step.
	wc.lpszClassName = ClassName;
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);

	if (!RegisterClassExW(&wc))
		return false;

	classRegistered_ = true;

	const DWORD style =
		WS_POPUP | WS_THICKFRAME |
		WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU;

	hwnd_ = CreateWindowExW(
		0,
		ClassName,
		L"DX11 ImGui Three-Thread Sample",
		style,
		100, 100, 1280, 800,
		nullptr, nullptr, instance_, this);

	if (!hwnd_)
	{
		Destroy();
		return false;
	}

	return true;
}

void Window::Destroy()
{
	if (hwnd_ && IsWindow(hwnd_))
		DestroyWindow(hwnd_);

	hwnd_ = nullptr;

	if (classRegistered_)
	{
		UnregisterClassW(ClassName, instance_);
		classRegistered_ = false;
	}
}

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

LRESULT CALLBACK Window::StaticWndProc(
	HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	Window* self = reinterpret_cast<Window*>(
		GetWindowLongPtrW(hwnd, GWLP_USERDATA));

	if (message == WM_NCCREATE)
	{
		const auto* createInfo =
			reinterpret_cast<const CREATESTRUCTW*>(lParam);

		self = static_cast<Window*>(createInfo->lpCreateParams);
		if (!self)
			return FALSE;

		self->hwnd_ = hwnd;
		SetWindowLongPtrW(
			hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
	}

	if (!self)
		return DefWindowProcW(hwnd, message, wParam, lParam);

	const LRESULT result =
		self->HandleMessage(hwnd, message, wParam, lParam);

	if (message == WM_NCDESTROY)
	{
		SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
		self->hwnd_ = nullptr;
	}

	return result;
}

float Window::DpiScale(HWND hwnd)
{
	const UINT dpi = GetDpiForWindow(hwnd);
	return static_cast<float>(dpi ? dpi : 96) / 96.0f;
}