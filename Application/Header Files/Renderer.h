#pragma once
#include "D3DResources.h"
#include "D3DMesh.h"
#include "ImGuiLayer.h"
#include "SceneCommandQueue.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>
#include <windows.h>

struct SceneSnapshot;
class InputQueue;
class SceneState;
class Window;

struct RendererRunContext
{
	HWND hwnd;
	std::atomic<bool>& running;
	SceneState& sceneState;
	InputQueue& inputQueue;
	std::atomic<uint64_t>& sceneResizeRequest;
	std::atomic<uint64_t>& mainResizeRequest;
	std::atomic<bool>& forceMainResize;
	std::atomic<bool>& interactiveResize;
#if defined(RENDERER_STARTUP_FAILURE_TESTS)
	bool forceInitializationFailureForTest = false;
	std::atomic<bool>* rendererReadyForTest = nullptr;
#endif
	Window* window = nullptr;
	SceneCommandQueue& sceneCommandQueue;
};

class Renderer final
{
public:
	void Run(const RendererRunContext& context);

private:
	bool ApplyMainResize(std::atomic<uint64_t>& mainResizeRequest, std::atomic<bool>& forceMainResize, std::atomic<bool>& interactiveResize);
	bool ApplySceneResize(std::atomic<uint64_t>& sceneResizeRequest, std::atomic<uint64_t>& mainResizeRequest);

	void RenderScene(const SceneSnapshot& snapshot);

	void DrawMainImGui(
		HWND hwnd,
		std::atomic<uint64_t>& sceneResizeRequest,
		const std::shared_ptr<const SceneSnapshot>& snapshot,
		SceneCommandQueue& sceneCommandQueue);

	void AssertRenderThread() const;

	ImGuiLayer imguiLayer_;
	D3DResources d3d_;

	void PumpRenderThreadMessages(std::atomic<bool>& running);

	uint64_t lastObservedRequest = 0;
	std::chrono::steady_clock::time_point lastRequestChange = std::chrono::steady_clock::now();
	std::chrono::steady_clock::time_point lastApplyTime = std::chrono::steady_clock::time_point{};
	bool hasApplied = false;

	bool hasResizeAttempt = false;
	std::chrono::steady_clock::time_point lastResizeAttempt = std::chrono::steady_clock::time_point{};

	std::thread::id renderThreadId_{};

	bool layoutBuilt_ = false;

	D3DMesh testMesh_;
};