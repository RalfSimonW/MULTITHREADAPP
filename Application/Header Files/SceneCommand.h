#pragma once

#include <array>
#include <cstdint>
#include <string>

struct SceneCommand
{
    enum class Type
    {
        SetTransform,
        SetAutoRotate,
        AddObject,
        RemoveObject,
        SetName
    };

    Type type{ };
    std::uint64_t objectId{};

    // Existing transform data
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{};

    bool autoRotateEnabled{ false };

    std::string objectName;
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

inline SceneCommand MakeAddObjectCommand(
    const std::string& name,
    const std::array<float, 3>& position,
    const std::array<float, 3>& rotation,
    const std::array<float, 3>& scale)
{
    SceneCommand command{};
    command.type = SceneCommand::Type::AddObject;
    command.objectName = name;
    command.position = position;
    command.rotation = rotation;
    command.scale = scale;
    return command;
}

inline SceneCommand MakeRemoveObjectCommand(std::uint64_t objectId)
{
    SceneCommand command{};
    command.type = SceneCommand::Type::RemoveObject;
    command.objectId = objectId;
    return command;
}

inline SceneCommand MakeSetNameCommand(std::uint64_t objectId, const std::string& name)
{
    SceneCommand command{};
    command.type = SceneCommand::Type::SetName;
    command.objectId = objectId;
    command.objectName = name;
    return command;
}
