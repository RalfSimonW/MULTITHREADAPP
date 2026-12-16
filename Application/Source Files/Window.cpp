#include "Window.h"

#include <windowsx.h>

#include <imgui.h>

#include "InputQueue.h"

#include "Diagnostics/ResizeDiag.h"
#include "ResizeUtils.h"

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

void Window::PublishRequestedCursor(int cursor) noexcept
{
	requestedCursor_.store(cursor, std::memory_order_relaxed);
}

int Window::RequestedCursor() const noexcept
{
	return requestedCursor_.load(std::memory_order_relaxed);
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

// -----------------------------------------------------------------------------
// Main HWND: This procedure runs only on the UI thread.
// It queues input, it does not call ImGui.
// -----------------------------------------------------------------------------
LRESULT Window::HandleMessage(
	HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
#if RESIZE_DIAG_ENABLED
	constexpr UINT IDT_RESIZE_SUMMARY = 1;
#endif
	switch (message)
	{
	case WM_NCCALCSIZE:
		// Remove the standard non-client frame; custom hit testing below
		// preserves resizing and dragging.
		if (wParam)
			return 0;
		break;

	case WM_NCHITTEST:
	{
		const float scale = DpiScale(hwnd);
		const int border = static_cast<int>(8.0f * scale);
		const int titleHeight = static_cast<int>(36.0f * scale);
		const int buttonsWidth = static_cast<int>(144.0f * scale);
		const bool maximized = IsZoomed(hwnd) != FALSE;

		RECT wr{};
		GetWindowRect(hwnd, &wr);

		const POINT screenPoint{
			GET_X_LPARAM(lParam),
			GET_Y_LPARAM(lParam)
		};

		// Only a restored window has resize borders.
		if (!maximized)
		{
			const bool left = screenPoint.x < wr.left + border;
			const bool right = screenPoint.x >= wr.right - border;
			const bool top = screenPoint.y < wr.top + border;
			const bool bottom = screenPoint.y >= wr.bottom - border;

			if (top && left) return HTTOPLEFT;
			if (top && right) return HTTOPRIGHT;
			if (bottom && left) return HTBOTTOMLEFT;
			if (bottom && right) return HTBOTTOMRIGHT;
			if (left) return HTLEFT;
			if (right) return HTRIGHT;
			if (top) return HTTOP;
			if (bottom) return HTBOTTOM;
		}

		POINT clientPoint = screenPoint;
		ScreenToClient(hwnd, &clientPoint);

		RECT clientRect{};
		GetClientRect(hwnd, &clientRect);

		if (clientPoint.y >= 0 && clientPoint.y < titleHeight)
		{
			// Keep the ImGui minimize/maximize/close buttons clickable.
			if (clientPoint.x >= clientRect.right - buttonsWidth)
				return HTCLIENT;

			return HTCAPTION;
		}

		return HTCLIENT;
	}

	case WM_ENTERSIZEMOVE:
	{
#if RESIZE_DIAG_ENABLED
		ResizeDiag::ResetResizeMeasurements();
#endif

		// Leave this disabled, as decided.
		// g_interactiveResize.store(true, std::memory_order_release);

		return 0;
	}

	case WM_SIZE:
	{
		const UINT width = LOWORD(lParam);
		const UINT height = HIWORD(lParam);

#if RESIZE_DIAG_ENABLED
		const auto n = ++ResizeDiag::wmSizeCount;

		ResizeDiag::Log(
			"WM_SIZE #%llu hwnd=%p size=%ux%u wParam=%llu",
			n,
			hwnd,
			width,
			height,
			static_cast<unsigned long long>(wParam));
#endif

		RECT rc{};
		GetClientRect(hwnd, &rc);

		mainResizeRequest_.store(
			ResizeUtils::PackSize(
				static_cast<UINT>(rc.right - rc.left),
				static_cast<UINT>(rc.bottom - rc.top)),
			std::memory_order_release);

		return 0;
	}

	case WM_EXITSIZEMOVE:
	{
		RECT rc{};
		GetClientRect(hwnd, &rc);

		mainResizeRequest_.store(
			ResizeUtils::PackSize(
				static_cast<UINT>(rc.right - rc.left),
				static_cast<UINT>(rc.bottom - rc.top)),
			std::memory_order_release);

		interactiveResize_.store(false, std::memory_order_release);
		forceMainResize_.store(true, std::memory_order_release);

#if RESIZE_DIAG_ENABLED
		SetTimer(hwnd, IDT_RESIZE_SUMMARY, 50, nullptr);
#endif
		return 0;
	}

	case WM_TIMER:
	{
#if RESIZE_DIAG_ENABLED
		if (wParam == IDT_RESIZE_SUMMARY)
		{
			const uint64_t requestedSize =
				mainResizeRequest_.load(std::memory_order_acquire);

			const uint64_t appliedSize =
				ResizeDiag::mainResizeAppliedSize.load(
					std::memory_order_acquire);

			// Keep waiting until the render thread has applied this size.
			if (requestedSize != 0 && requestedSize == appliedSize)
			{
				KillTimer(hwnd, IDT_RESIZE_SUMMARY);

				UINT width = 0;
				UINT height = 0;
				ResizeUtils::UnpackSize(requestedSize, width, height);

				ResizeDiag::Log(
					"Final main resize applied: size=%ux%u",
					width,
					height);

				ResizeDiag::EndResizeMeasurements("final size acknowledged");
			}

			return 0;
		}
#endif
		break;
	}

	case WM_DPICHANGED:
	{
		const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
		SetWindowPos(
			hwnd, nullptr,
			suggested->left, suggested->top,
			suggested->right - suggested->left,
			suggested->bottom - suggested->top,
			SWP_NOZORDER | SWP_NOACTIVATE);
		return 0;
	}

	case WM_SETCURSOR:
	{
		// Only override the cursor over the client area.
		if (LOWORD(lParam) == HTCLIENT)
		{
			LPCWSTR cursorId = MAKEINTRESOURCEW(32512); // Arrow

			switch (static_cast<ImGuiMouseCursor>(RequestedCursor()))
			{
			case ImGuiMouseCursor_TextInput:
				cursorId = MAKEINTRESOURCEW(32513); // I-beam
				break;

			case ImGuiMouseCursor_ResizeAll:
				cursorId = MAKEINTRESOURCEW(32646);
				break;

			case ImGuiMouseCursor_ResizeEW:
				cursorId = MAKEINTRESOURCEW(32644);
				break;

			case ImGuiMouseCursor_ResizeNS:
				cursorId = MAKEINTRESOURCEW(32645);
				break;

			case ImGuiMouseCursor_ResizeNESW:
				cursorId = MAKEINTRESOURCEW(32643);
				break;

			case ImGuiMouseCursor_ResizeNWSE:
				cursorId = MAKEINTRESOURCEW(32642);
				break;

			case ImGuiMouseCursor_Hand:
				cursorId = MAKEINTRESOURCEW(32649);
				break;

			case ImGuiMouseCursor_NotAllowed:
				cursorId = MAKEINTRESOURCEW(32648);
				break;

			case ImGuiMouseCursor_None:
				SetCursor(nullptr);
				return TRUE;

			case ImGuiMouseCursor_Arrow:
			default:
				cursorId = MAKEINTRESOURCEW(32512);
				break;
			}

			SetCursor(LoadCursorW(nullptr, cursorId));
			return TRUE;
		}

		break; // Let default window handling handle non-client areas.
	}

	case WM_MOUSEMOVE:
	case WM_LBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_RBUTTONDOWN:
	case WM_RBUTTONUP:
	case WM_MBUTTONDOWN:
	case WM_MBUTTONUP:
	case WM_XBUTTONDOWN:
	case WM_XBUTTONUP:
	case WM_MOUSEWHEEL:
	case WM_MOUSEHWHEEL:
	case WM_KEYDOWN:
	case WM_KEYUP:
	case WM_SYSKEYDOWN:
	case WM_SYSKEYUP:
	case WM_CHAR:
	case WM_SETFOCUS:
	case WM_KILLFOCUS:
		QueueInput(inputQueue_, message, wParam, lParam);

		// Capture/release stays on the HWND-owning UI thread.
		if (message == WM_LBUTTONDOWN ||
			message == WM_RBUTTONDOWN ||
			message == WM_MBUTTONDOWN ||
			message == WM_XBUTTONDOWN)
		{
			SetCapture(hwnd);
		}
		else if (message == WM_LBUTTONUP ||
			message == WM_RBUTTONUP ||
			message == WM_MBUTTONUP ||
			message == WM_XBUTTONUP)
		{
			ReleaseCapture();
		}

		// Let Windows handle system shortcuts such as Alt+F4.
		if (message == WM_SYSKEYDOWN || message == WM_SYSKEYUP)
			return DefWindowProcW(hwnd, message, wParam, lParam);

		return 0;

	case WM_CLOSE:
		running_.store(false, std::memory_order_release);
		PostQuitMessage(0);
		return 0;

	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}

	return DefWindowProcW(hwnd, message, wParam, lParam);
}
