#include "AssimpMeshConverter.h"

#include <assimp/mesh.h>

#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

MeshData ConvertAssimpMesh(const aiMesh& source)
{
    if (source.mNumVertices == 0 || source.mVertices == nullptr)
    {
        return {};
    }

    if (source.mNumVertices >
        static_cast<unsigned int>(
            std::numeric_limits<std::uint16_t>::max()) + 1u)
    {
        throw std::runtime_error(
            "Mesh has more vertices than 16-bit indices can address.");
    }

    std::vector<MeshVertex> vertices;
    vertices.reserve(source.mNumVertices);

    for (unsigned int i = 0; i < source.mNumVertices; ++i)
    {
        MeshVertex vertex{};

        const auto& position = source.mVertices[i];
        vertex.position[0] = position.x;
        vertex.position[1] = position.y;
        vertex.position[2] = position.z;

        if (source.HasNormals())
        {
            const auto& normal = source.mNormals[i];
            vertex.normal[0] = normal.x;
            vertex.normal[1] = normal.y;
            vertex.normal[2] = normal.z;
        }

        vertices.push_back(vertex);
    }

    std::vector<std::uint16_t> indices;
    indices.reserve(static_cast<std::size_t>(source.mNumFaces) * 3);

    for (unsigned int faceIndex = 0; faceIndex < source.mNumFaces; ++faceIndex)
    {
        const aiFace& face = source.mFaces[faceIndex];

        if (face.mNumIndices != 3 || face.mIndices == nullptr)
        {
            throw std::runtime_error(
                "Expected triangulated Assimp mesh faces.");
        }

        for (unsigned int i = 0; i < 3; ++i)
        {
            const unsigned int index = face.mIndices[i];

            if (index >= source.mNumVertices)
            {
                throw std::runtime_error(
                    "Assimp mesh contains an out-of-range vertex index.");
            }

            indices.push_back(static_cast<std::uint16_t>(index));
        }
    }

    return MeshData(std::move(vertices), std::move(indices));
}
