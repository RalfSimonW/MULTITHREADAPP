#include "SceneWorker.h"

#include <chrono>
#include <memory>
#include <thread>

SceneWorker::SceneWorker(
    SceneState& sceneState,
    const std::atomic<bool>& running)
    : sceneState_(sceneState),
    running_(running)
{
}

void SceneWorker::Run()
{
    float angle = 0.0f;

    while (running_.load(std::memory_order_acquire))
    {
        angle += 0.015f;
        if (angle > 6.2831853f)
            angle -= 6.2831853f;

        auto next = std::make_shared<SceneSnapshot>();
        next->angle = angle;

        sceneState_.Publish(
            std::const_pointer_cast<const SceneSnapshot>(next));

        std::this_thread::sleep_for(
            std::chrono::milliseconds(16));
    }
}
