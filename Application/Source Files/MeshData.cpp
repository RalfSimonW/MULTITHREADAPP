#include "MeshData.h"

#include <stdexcept>
#include <utility>

MeshData::MeshData(
    std::vector<MeshVertex> vertices,
    std::vector<std::uint16_t> indices)
    : vertices_(std::move(vertices)),
    indices_(std::move(indices))
{
    if (indices_.size() % 3 != 0)
    {
        throw std::invalid_argument(
            "MeshData indices must describe a triangle list.");
    }

    for (const std::uint16_t index : indices_)
    {
        if (index >= vertices_.size())
        {
            throw std::invalid_argument(
                "MeshData index is outside the vertex array.");
        }
    }
}

const std::vector<MeshVertex>& MeshData::GetVertices() const noexcept
{
    return vertices_;
}

const std::vector<std::uint16_t>& MeshData::GetIndices() const noexcept
{
    return indices_;
}

bool MeshData::IsEmpty() const noexcept
{
    return vertices_.empty() || indices_.empty();
}
