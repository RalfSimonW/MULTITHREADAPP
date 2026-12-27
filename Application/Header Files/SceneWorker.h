#pragma once

#include "SceneState.h"
#include "SceneCommandQueue.h"

#include <atomic>
#include <vector>

// Scene worker: simulation only; it never calls ImGui or D3D11
class SceneWorker final
{
public:
    SceneWorker(
        SceneState& sceneState,
        const std::atomic<bool>& running,
        SceneCommandQueue& commandQueue);

    void Run();

    void ApplySceneCommands(
        std::vector<SceneObjectSnapshot>& objects,
        const std::vector<SceneCommand>& commands);

private:
    SceneState& sceneState_;
    const std::atomic<bool>& running_;
	SceneCommandQueue& commandQueue_;
    std::vector<SceneObjectSnapshot> objects_;
    bool autoRotateEnabled_{ false };
    std::uint64_t nextObjectId_{ 1 };
};
