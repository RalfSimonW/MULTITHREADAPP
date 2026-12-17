#pragma once

#include <atomic>
#include <memory>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct SceneObjectSnapshot
{
    std::uint64_t id = 0;
    std::string name;

    std::array<float, 3> position{ 0.0f, 0.0f, 0.0f };
    std::array<float, 3> rotation{ 0.0f, 0.0f, 0.0f };
    std::array<float, 3> scale{ 1.0f, 1.0f, 1.0f };
};

struct SceneSnapshot
{
    float angle = 0.0f;
    std::vector<SceneObjectSnapshot> objects;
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
