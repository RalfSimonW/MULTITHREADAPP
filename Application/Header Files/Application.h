#pragma once

#include <atomic>
#include <cstdint>
#include <thread>
#include <windows.h>

#include "InputQueue.h"
#include "SceneCommandQueue.h"
#include "SceneState.h"
#include "SceneWorker.h"
#include <Renderer.h>
#include "Window.h"

class Application final
{
public:
	Application();

	int Run(HINSTANCE instance, int showCommand);

private:
	void RunWorkers();

	void RunMessageLoop();
	void Shutdown();

	bool InitializeWindow(HINSTANCE instance, int showCommand);

	std::atomic<bool> running_{ true };

	std::atomic<uint64_t> mainResizeRequest_{ 0 };
	std::atomic<bool> interactiveResize_{ false };
	std::atomic<bool> forceMainResize_{ false };

	InputQueue inputQueue_;

	Window window_;

	std::atomic<uint64_t> sceneResizeRequest_{ 0 };

	std::thread sceneThread_;
	std::thread renderThread_;

	SceneState sceneState_;
	SceneCommandQueue sceneCommandQueue_;
	SceneWorker sceneWorker_{ sceneState_, running_, sceneCommandQueue_ };

	Renderer renderer_;
};
