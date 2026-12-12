#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include <algorithm>
#include <functional>
#include <cstring>

#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"

#include "D3DResources.h"
#include "ImGuiLayer.h"
#include "InputQueue.h"
#include "SceneState.h"
#include "SceneWorker.h"
#include "Renderer.h"

#include "Diagnostics\ResizeDiag.h"
#include "ResizeUtils.h"

#include "Window.h"

using Microsoft::WRL::ComPtr;

#ifndef SINGLE_THREAD_RENDER_TEST
#define SINGLE_THREAD_RENDER_TEST 0
#endif

static std::atomic<bool> g_running{ true };

static SceneState g_sceneState;

static std::atomic<uint64_t> g_mainResizeRequest{ 0 };
static std::atomic<uint64_t> g_sceneResizeRequest{ 0 };

static std::atomic<bool> g_interactiveResize{ false };
static std::atomic<bool> g_forceMainResize{ false };

static InputQueue g_inputQueue;

// -----------------------------------------------------------------------------
// Logging and D3D helpers
// -----------------------------------------------------------------------------

static void Log(const char* text)
{
	OutputDebugStringA(text);
	OutputDebugStringA("\n");
}

static void LogHr(const char* operation, HRESULT hr)
{
	char text[256]{};
	std::snprintf(
		text, sizeof(text),
		"%s failed (HRESULT=0x%08lX)",
		operation, static_cast<unsigned long>(hr));
	Log(text);
}

// -----------------------------------------------------------------------------
// Window
// -----------------------------------------------------------------------------


// -----------------------------------------------------------------------------
// Application
// -----------------------------------------------------------------------------

class Application final
{
public:
	Application()
		: window_(g_inputQueue, g_mainResizeRequest, g_interactiveResize, g_forceMainResize, g_running)
	{
	}

	int Run(HINSTANCE instance, int showCommand);

private:
	Window window_;
	std::thread sceneThread_;
	std::thread renderThread_;
	SceneWorker sceneWorker_{ g_sceneState, g_running };
	Renderer renderer_;
};

int Application::Run(HINSTANCE instance, int showCommand)
{
	// Must happen before creating any HWND
	SetProcessDpiAwarenessContext(
		DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	if (!window_.Create(instance))
		return 1;

	RECT rc{};
	GetClientRect(window_.Handle(), &rc);

	g_mainResizeRequest.store(
		ResizeUtils::PackSize(
			static_cast<UINT>(rc.right - rc.left),
			static_cast<UINT>(rc.bottom - rc.top)),
		std::memory_order_release);

	window_.Show(showCommand);

	sceneThread_ =
		std::thread(&SceneWorker::Run, &sceneWorker_);

#if SINGLE_THREAD_RENDER_TEST
	renderer_.Run(window_.Handle(), g_running, g_sceneState, g_inputQueue, g_sceneResizeRequest, g_mainResizeRequest,
		g_forceMainResize, g_interactiveResize);
#else
	renderThread_ = std::thread(&Renderer::Run, &renderer_, window_.Handle(), std::ref(g_running), std::ref(g_sceneState),
		std::ref(g_inputQueue),	std::ref(g_sceneResizeRequest), std::ref(g_mainResizeRequest), std::ref(g_forceMainResize),
		std::ref(g_interactiveResize));

	MSG msg{};
	while (GetMessageW(&msg, nullptr, 0, 0) > 0)
	{
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
#endif

	g_running.store(false, std::memory_order_release);

	if (sceneThread_.joinable())
		sceneThread_.join();

#if !SINGLE_THREAD_RENDER_TEST
	if (renderThread_.joinable())
		renderThread_.join();
#endif

	window_.Destroy();

	return 0;
}


// -----------------------------------------------------------------------------
// UI thread entry point: creates and pumps the main HWND.
// -----------------------------------------------------------------------------

int WINAPI wWinMain(
    _In_ HINSTANCE instance,
    _In_opt_ HINSTANCE prevInstance,
    _In_ PWSTR cmdLine,
    _In_ int showCommand)
{
    Application app;
    return app.Run(instance, showCommand);
}
