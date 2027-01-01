#pragma once

#include "MeshData.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

struct ImportedNodeData
{
    std::string name;

    // Assimp matrix elements stored in row-major order:
    // a1..a4, b1..b4, c1..c4, d1..d4.
    std::array<float, 16> localTransform{};

    // Indices into ImportedModelData::meshes.
    std::vector<std::size_t> meshIndices;

    std::vector<ImportedNodeData> children;
};

struct ImportedModelData
{
    std::vector<MeshData> meshes;
    ImportedNodeData root;
};
