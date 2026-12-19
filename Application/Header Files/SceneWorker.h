#pragma once

#include "SceneState.h"
#include "SceneCommandQueue.h"

#include <atomic>

// Scene worker: simulation only; it never calls ImGui or D3D11
class SceneWorker final
{
public:
    SceneWorker(
        SceneState& sceneState,
        const std::atomic<bool>& running,
        SceneCommandQueue& commandQueue);

    void Run();

private:
    SceneState& sceneState_;
    const std::atomic<bool>& running_;
	SceneCommandQueue& commandQueue_;
};
