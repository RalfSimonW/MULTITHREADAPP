#pragma once

#include "SceneCommand.h"

#include <mutex>
#include <vector>

class SceneCommandQueue final
{
public:
    void Push(SceneCommand command);
    std::vector<SceneCommand> TakeAll();

private:
    std::mutex mutex_;
    std::vector<SceneCommand> commands_;
};
