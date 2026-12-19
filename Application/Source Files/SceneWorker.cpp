#include "SceneWorker.h"

#include <chrono>
#include <memory>
#include <thread>

SceneWorker::SceneWorker(
    SceneState& sceneState,
    const std::atomic<bool>& running,
    SceneCommandQueue& commandQueue)
    : sceneState_(sceneState),
    running_(running),
    commandQueue_(commandQueue)
{
    objects_.push_back(SceneObjectSnapshot{
    1,
    "Rotating object",
    { 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f },
    { 1.0f, 1.0f, 1.0f }
        });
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

        next->objects.push_back({
            1,                          // Stable ID
            "Rotating object",
            { 0.0f, 0.0f, 0.0f },      // Position
            { 0.0f, angle, 0.0f },     // Rotation
            { 1.0f, 1.0f, 1.0f }       // Scale
            });

        const std::vector<SceneCommand> commands = commandQueue_.TakeAll();
        ApplySceneCommands(objects_, commands);

        sceneState_.Publish(next);

        std::this_thread::sleep_for(
            std::chrono::milliseconds(16));
    }
}

void SceneWorker::ApplySceneCommands(std::vector<SceneObjectSnapshot>& objects, const std::vector<SceneCommand>& commands)
{
    for (const SceneCommand& command : commands)
    {
        if (command.type != SceneCommand::Type::SetTransform)
            continue;

        for (SceneObjectSnapshot& object : objects)
        {
            if (object.id != command.objectId)
                continue;

            object.position = command.position;
            object.rotation = command.rotation;
            object.scale = command.scale;
            break;
        }
    }
}
