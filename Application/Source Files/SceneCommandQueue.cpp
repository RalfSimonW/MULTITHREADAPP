#include "SceneCommandQueue.h"

void SceneCommandQueue::Push(SceneCommand command)
{
    std::lock_guard lock(mutex_);
    commands_.push_back(std::move(command));
}

std::vector<SceneCommand> SceneCommandQueue::TakeAll()
{
    std::lock_guard lock(mutex_);
    std::vector<SceneCommand> result;
    result.swap(commands_);
    return result;
}
