#include "AssimpModelLoader.h"

#include "AssimpMeshConverter.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

std::vector<MeshData> AssimpModelLoader::Load(
    const std::filesystem::path& filePath)
{
    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        filePath.string(),
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_ConvertToLeftHanded |
        aiProcess_GenNormals);

    if (scene == nullptr ||
        scene->mRootNode == nullptr ||
        scene->mNumMeshes == 0)
    {
        throw std::runtime_error(
            "Assimp could not load model '" + filePath.string() +
            "': " + importer.GetErrorString());
    }

    std::vector<MeshData> meshes;
    meshes.reserve(scene->mNumMeshes);

    for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
    {
        if (scene->mMeshes[i] == nullptr)
        {
            throw std::runtime_error(
                "Assimp returned a null mesh for '" +
                filePath.string() + "'.");
        }

        meshes.push_back(ConvertAssimpMesh(*scene->mMeshes[i]));
    }

    return meshes;
}
