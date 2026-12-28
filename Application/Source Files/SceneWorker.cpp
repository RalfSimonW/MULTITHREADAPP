#include "SceneWorker.h"
#include "SceneCommand.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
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

    objects_.push_back(SceneObjectSnapshot{
    2,
    "Second object",
    { 0.65f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 0.0f },
    { 0.65f, 0.65f, 1.0f }
        });
}

void SceneWorker::Run()
{
    constexpr float twoPi = 6.283185307f;
    constexpr float angularSpeed = 1.0f; // radians per second

    auto previousTick = std::chrono::steady_clock::now();

    while (running_.load(std::memory_order_acquire))
    {
        const auto now = std::chrono::steady_clock::now();
        float deltaSeconds =
            std::chrono::duration<float>(now - previousTick).count();
        previousTick = now;

        // Avoid a large rotation jump if the worker is paused or delayed.
        deltaSeconds = std::min(deltaSeconds, 0.1f);

        const std::vector<SceneCommand> commands = commandQueue_.TakeAll();
        ApplySceneCommands(objects_, commands);

        for (SceneObjectSnapshot& object : objects_)
        {
            if (autoRotateEnabled_)
            {
                float& rotationZ = object.rotation[2];
                rotationZ = std::fmod(rotationZ + angularSpeed * deltaSeconds, twoPi);
                if (rotationZ < 0.0f)
                    rotationZ += twoPi;
            }
        }

        auto next = std::make_shared<SceneSnapshot>();
        next->objects = objects_;

        sceneState_.Publish(next);

        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

}

void SceneWorker::ApplySceneCommands(std::vector<SceneObjectSnapshot>& objects, const std::vector<SceneCommand>& commands)
{
    for (const SceneObjectSnapshot& object : objects)
    {
        if (object.id >= nextObjectId_)
            nextObjectId_ = object.id + 1;
    }

    for (const SceneCommand& command : commands)
    {
        switch (command.type)
        {
        case SceneCommand::Type::SetTransform:
            for (SceneObjectSnapshot& object : objects)
            {
                if (object.id != command.objectId)
                    continue;

                object.position = command.position;
                object.rotation = command.rotation;
                object.scale = command.scale;
                break;
            }
            break;
        case SceneCommand::Type::SetAutoRotate:
            autoRotateEnabled_ = command.autoRotateEnabled;
            break;
        case SceneCommand::Type::AddObject:
            {
                SceneObjectSnapshot object{};
                object.id = nextObjectId_++;
                object.name = command.objectName.empty() ? "Object " + std::to_string(object.id) : command.objectName;
                object.position = command.position;
                object.rotation = command.rotation;
                object.scale = command.scale;
        
                objects.push_back(std::move(object));
            }
            break;
        case SceneCommand::Type::RemoveObject:
            objects.erase(
                std::remove_if(
                    objects.begin(),
                    objects.end(),
                    [&command](const SceneObjectSnapshot& object)
                    {
                        return object.id == command.objectId;
                    }),
                objects.end());
            break;
        case SceneCommand::Type::SetName:
            for (SceneObjectSnapshot& object : objects)
            {
                if (object.id == command.objectId)
                {
                    object.name = command.objectName;
                    break;
                }
            }
            break;
        }
    }
}
