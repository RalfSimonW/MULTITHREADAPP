#pragma once

#include "MeshData.h"

#include <filesystem>
#include <vector>

class AssimpModelLoader
{
public:
    // Loads and converts all meshes in the file.
    // Does not create D3D resources or call the immediate context.
    static std::vector<MeshData> Load(
        const std::filesystem::path& filePath);
};
