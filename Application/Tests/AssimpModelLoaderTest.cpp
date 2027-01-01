#include "AssimpModelLoader.h"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    std::size_t CountMeshReferences(const ImportedNodeData& node)
    {
        std::size_t count = node.meshIndices.size();

        for (const ImportedNodeData& child : node.children)
            count += CountMeshReferences(child);

        return count;
    }

    struct TemporaryFile
    {
        std::filesystem::path path;

        ~TemporaryFile()
        {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    };

    void RunAssimpModelLoaderTest()
    {
        const auto uniquePart =
            std::chrono::steady_clock::now().time_since_epoch().count();

        TemporaryFile tempFile{
            std::filesystem::temp_directory_path() /
            ("assimp_model_loader_test_" +
             std::to_string(uniquePart) + ".obj")
        };

        {
            std::ofstream obj(tempFile.path);
            if (!obj)
                throw std::runtime_error("Could not create temporary OBJ file.");

            obj << "v 0 0 0\n"
                "v 1 0 0\n"
                "v 0 1 0\n"
                "f 1 2 3\n";

            if (!obj)
                throw std::runtime_error("Could not write temporary OBJ file.");
        }

        const ImportedModelData model =
            AssimpModelLoader::Load(tempFile.path);

        Require(model.meshes.size() == 1,
            "Expected the OBJ to import as one mesh.");

        Require(model.meshes[0].GetVertices().size() == 3,
            "Expected the imported mesh to have three vertices.");

        Require(model.meshes[0].GetIndices().size() == 3,
            "Expected the imported mesh to have three indices.");

        for (const std::uint16_t index : model.meshes[0].GetIndices())
        {
            Require(index < model.meshes[0].GetVertices().size(),
                "Imported mesh contains an out-of-range index.");
        }

        Require(CountMeshReferences(model.root) == 1,
            "Expected the node tree to reference the imported mesh.");

        for (const std::size_t meshIndex : model.root.meshIndices)
        {
            Require(meshIndex < model.meshes.size(),
                "Root node contains an invalid mesh reference.");
        }
    }
}

int main()
{
    try
    {
        RunAssimpModelLoaderTest();
        std::cout << "Assimp model loader test passed.\n";
        return 0;
    }
    catch (const std::exception& exception)
    {
        std::cerr << "Assimp model loader test failed: "
            << exception.what() << '\n';
        return 1;
    }
}
