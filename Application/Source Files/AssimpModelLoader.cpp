#include "AssimpModelLoader.h"

#include "AssimpMeshConverter.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    ImportedNodeData CopyNode(const aiNode& source, unsigned int meshCount)
    {
        ImportedNodeData node;
        node.name = source.mName.C_Str();

        const aiMatrix4x4& transform = source.mTransformation;
        node.localTransform = {
            transform.a1, transform.a2, transform.a3, transform.a4,
            transform.b1, transform.b2, transform.b3, transform.b4,
            transform.c1, transform.c2, transform.c3, transform.c4,
            transform.d1, transform.d2, transform.d3, transform.d4
        };

        if (source.mNumMeshes > 0 && source.mMeshes == nullptr)
            throw std::runtime_error("Assimp node has a null mesh-index array.");

        node.meshIndices.reserve(source.mNumMeshes);

        for (unsigned int i = 0; i < source.mNumMeshes; ++i)
        {
            const unsigned int meshIndex = source.mMeshes[i];

            if (meshIndex >= meshCount)
                throw std::runtime_error(
                    "Assimp node contains an invalid mesh index.");

            node.meshIndices.push_back(meshIndex);
        }

        if (source.mNumChildren > 0 && source.mChildren == nullptr)
            throw std::runtime_error("Assimp node has a null child-node array.");

        node.children.reserve(source.mNumChildren);

        for (unsigned int i = 0; i < source.mNumChildren; ++i)
        {
            if (source.mChildren[i] == nullptr)
                throw std::runtime_error("Assimp node contains a null child.");

            node.children.push_back(
                CopyNode(*source.mChildren[i], meshCount));
        }

        return node;
    }
}

ImportedModelData AssimpModelLoader::Load(
    const std::filesystem::path& filePath)
{
    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        filePath.string(),
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_ConvertToLeftHanded |
        aiProcess_GenNormals);

    if (scene == nullptr)
    {
        throw std::runtime_error(
            "Assimp could not load model '" + filePath.string() +
            "': " + importer.GetErrorString());
    }

    if (scene->mRootNode == nullptr)
    {
        throw std::runtime_error(
            "Assimp scene has no root node: '" + filePath.string() + "'.");
    }

    if (scene->mNumMeshes == 0 || scene->mMeshes == nullptr)
    {
        throw std::runtime_error(
            "Assimp scene contains no meshes: '" + filePath.string() + "'.");
    }

    ImportedModelData model;
    model.meshes.reserve(scene->mNumMeshes);

    for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
    {
        if (scene->mMeshes[i] == nullptr)
        {
            throw std::runtime_error(
                "Assimp returned a null mesh for '" +
                filePath.string() + "'.");
        }

        model.meshes.push_back(
            ConvertAssimpMesh(*scene->mMeshes[i]));
    }

    model.root = CopyNode(*scene->mRootNode, scene->mNumMeshes);

    return model;
}
