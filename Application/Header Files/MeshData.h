#pragma once

#include <cstdint>
#include <vector>

struct MeshVertex
{
    float position[3]{};
    float normal[3]{};
};

class MeshData
{
public:
    MeshData() = default;

    MeshData(
        std::vector<MeshVertex> vertices,
        std::vector<std::uint16_t> indices);

    const std::vector<MeshVertex>& GetVertices() const noexcept;
    const std::vector<std::uint16_t>& GetIndices() const noexcept;

    bool IsEmpty() const noexcept;

private:
    std::vector<MeshVertex> vertices_;
    std::vector<std::uint16_t> indices_;
};
