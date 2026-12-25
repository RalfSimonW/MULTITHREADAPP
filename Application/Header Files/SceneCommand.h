#pragma once

#include <array>
#include <cstdint>

struct SceneCommand
{
    enum class Type
    {
        SetTransform,
        SetAutoRotate
    };

    Type type{ };
    std::uint64_t objectId{};

    // Existing transform data
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{};

    bool autoRotateEnabled{ false };
};

inline SceneCommand MakeSetTransformCommand(
    uint64_t objectId,
    const std::array<float, 3>& position,
    const std::array<float, 3>& rotation,
    const std::array<float, 3>& scale)
{
    SceneCommand command{};
    command.type = SceneCommand::Type::SetTransform;
    command.objectId = objectId;
    command.position = position;
    command.rotation = rotation;
    command.scale = scale;
    return command;
}

inline SceneCommand MakeSetAutoRotateCommand(bool enabled)
{
    SceneCommand command{};
    command.type = SceneCommand::Type::SetAutoRotate;
    command.autoRotateEnabled = enabled;
    return command;
}
