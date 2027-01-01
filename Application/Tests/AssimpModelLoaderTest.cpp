#include "AssimpModelLoader.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <system_error>

void RunAssimpModelLoaderTest()
{
    const auto path =
        std::filesystem::temp_directory_path() /
        "duck_ai_assimp_loader_test.obj";

    {
        std::ofstream obj(path);
        if (!obj)
            throw std::runtime_error("Could not create temporary OBJ test file.");

        obj << "v 0 0 0\n"
            "v 1 0 0\n"
            "v 0 1 0\n"
            "f 1 2 3\n";
    }

    try
    {
        const auto meshes = AssimpModelLoader::Load(path);

        assert(meshes.size() == 1);
        assert(meshes[0].GetVertices().size() == 3);
        assert(meshes[0].GetIndices().size() == 3);

        for (const auto index : meshes[0].GetIndices())
            assert(index < meshes[0].GetVertices().size());
    }
    catch (...)
    {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        throw;
    }

    std::error_code ignored;
    std::filesystem::remove(path, ignored);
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