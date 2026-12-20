#pragma once

#include <array>
#include <cstdint>

struct SceneCommand
{
    enum class Type
    {
        SetTransform
    };

    Type type{ Type::SetTransform };
    std::uint64_t objectId{};

    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{ 1.0f, 1.0f, 1.0f };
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
