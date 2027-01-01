#pragma once

#include "ImportedModelData.h"

#include <filesystem>

class AssimpModelLoader
{
public:
    static ImportedModelData Load(
        const std::filesystem::path& filePath);
};
