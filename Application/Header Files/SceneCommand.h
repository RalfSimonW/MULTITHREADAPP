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
