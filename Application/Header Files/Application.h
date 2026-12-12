#pragma once

#include <atomic>
#include <cstdint>
#include <thread>
#include <windows.h>

#include "InputQueue.h"
#include "SceneState.h"
#include "SceneWorker.h"
#include "Renderer.h"
#include "Window.h"

class Application final
{
public:
	Application()
		: window_(inputQueue_, mainResizeRequest_, interactiveResize_, forceMainResize_, running_)
	{
	}

	int Run(HINSTANCE instance, int showCommand);

private:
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
	SceneWorker sceneWorker_{ sceneState_, running_ };

	Renderer renderer_;
};
