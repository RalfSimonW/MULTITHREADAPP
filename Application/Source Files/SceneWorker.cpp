#include "SceneWorker.h"

#include <chrono>
#include <cmath>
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
    constexpr float twoPi = 6.283185307f;

    while (running_.load(std::memory_order_acquire))
    {
        const std::vector<SceneCommand> commands = commandQueue_.TakeAll();
        ApplySceneCommands(objects_, commands);

        if (!objects_.empty())
        {
            float& rotationZ = objects_[0].rotation[2];
            rotationZ = std::fmod(rotationZ + 0.015f, twoPi);

            if (rotationZ < 0.0f)
                rotationZ += twoPi;
        }

        auto next = std::make_shared<SceneSnapshot>();
        next->objects = objects_;
        next->angle = objects_.empty() ? 0.0f : objects_[0].rotation[2];

        sceneState_.Publish(next);

        std::this_thread::sleep_for(std::chrono::milliseconds(16));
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
