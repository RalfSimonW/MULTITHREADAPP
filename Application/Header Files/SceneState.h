#pragma once

#include <atomic>
#include <memory>

struct SceneSnapshot
{
    float angle = 0.0f;
};

class SceneState final
{
public:
    SceneState();

    void Publish(std::shared_ptr<const SceneSnapshot> snapshot);
    std::shared_ptr<const SceneSnapshot> Load() const;

private:
    std::atomic<std::shared_ptr<const SceneSnapshot>> snapshot_;
};
