#include "Application.h"
#include "ResizeUtils.h"

#include <functional>

#ifndef SINGLE_THREAD_RENDER_TEST
#define SINGLE_THREAD_RENDER_TEST 0
#endif

Application::Application() : window_(inputQueue_, mainResizeRequest_, interactiveResize_, forceMainResize_, running_)
{
}

void Application::RunWorkers()
{
	sceneThread_ =
		std::thread(&SceneWorker::Run, &sceneWorker_);

#if SINGLE_THREAD_RENDER_TEST
	renderer_.Run(window_.Handle(), running_, sceneState_, inputQueue_, sceneResizeRequest_, mainResizeRequest_,
		forceMainResize_, interactiveResize_);
#else
	renderThread_ = std::thread(&Renderer::Run, &renderer_, window_.Handle(), std::ref(running_), std::ref(sceneState_),
		std::ref(inputQueue_), std::ref(sceneResizeRequest_), std::ref(mainResizeRequest_), std::ref(forceMainResize_),
		std::ref(interactiveResize_));

	RunMessageLoop();
#endif
}

void Application::RunMessageLoop()
{
	MSG msg{};
	while (running_.load(std::memory_order_acquire))
	{
		const BOOL result = GetMessageW(&msg, nullptr, 0, 0);
		if (result <= 0)
			break;

		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
}

void Application::Shutdown()
{
	running_.store(false, std::memory_order_release);

	if (sceneThread_.joinable())
		sceneThread_.join();

#if !SINGLE_THREAD_RENDER_TEST
	if (renderThread_.joinable())
		renderThread_.join();
#endif

	window_.Destroy();
}

bool Application::InitializeWindow(HINSTANCE instance, int showCommand)
{
	// Must happen before creating any HWND
	SetProcessDpiAwarenessContext(
		DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	if (!window_.Create(instance))
		return false;

	RECT rc{};
	GetClientRect(window_.Handle(), &rc);

	mainResizeRequest_.store(
		ResizeUtils::PackSize(
			static_cast<UINT>(rc.right - rc.left),
			static_cast<UINT>(rc.bottom - rc.top)),
		std::memory_order_release);

	window_.Show(showCommand);

	return true;
}

int Application::Run(HINSTANCE instance, int showCommand)
{
	if (!InitializeWindow(instance, showCommand))
		return 1;

	RunWorkers();

	Shutdown();

	return 0;
}
