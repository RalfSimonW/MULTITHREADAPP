#include "SceneState.h"

SceneState::SceneState()
    : snapshot_(std::make_shared<const SceneSnapshot>())
{
}

void SceneState::Publish(
    std::shared_ptr<const SceneSnapshot> snapshot)
{
    snapshot_.store(snapshot, std::memory_order_release);
}

std::shared_ptr<const SceneSnapshot> SceneState::Load() const
{
    return snapshot_.load(std::memory_order_acquire);
}
