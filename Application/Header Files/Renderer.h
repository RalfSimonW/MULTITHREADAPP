#pragma once
#include "D3DResources.h"
#include "ImGuiLayer.h"

#include <chrono>
#include <cstdint>

struct SceneSnapshot;

class Renderer final
{
public:
	void Run();

private:
	bool ApplyMainResize();
	bool ApplySceneResize();

	void RenderScene(const SceneSnapshot& snapshot);

private:
	ImGuiLayer imguiLayer_;
	D3DResources d3d_;

	uint64_t lastObservedRequest = 0;
	std::chrono::steady_clock::time_point lastRequestChange = std::chrono::steady_clock::now();
	std::chrono::steady_clock::time_point lastApplyTime = std::chrono::steady_clock::time_point{};
	bool hasApplied = false;

	bool hasResizeAttempt = false;
	std::chrono::steady_clock::time_point lastResizeAttempt = std::chrono::steady_clock::time_point{};
};