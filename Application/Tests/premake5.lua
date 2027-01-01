project "SHARED_STATE_TESTS"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"

    files
    {
        "SharedStateTests.cpp",
        "../Source Files/InputQueue.cpp",
        "../Source Files/SceneState.cpp",
        "../Source Files/SceneCommandQueue.cpp",
        "../Source Files/SceneWorker.cpp",
        "../Header Files/InputQueue.h",
        "../Header Files/SceneState.h",
        "../Header Files/SceneCommand.h",
        "../Header Files/SceneCommandQueue.h",
        "../Header Files/SceneWorker.h",
        "../Header Files/SceneSnapshot.h",
    }

    targetdir ("%{wks.location}/bin/%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}/tests")

    includedirs
    {
        "../Header Files",
    }

    filter "system:windows"
        systemversion "latest"
    filter {}

    include "renderer_startup_failure_test.lua"
    include "renderer_startup_success_test.lua"
    include "assimp_model_loader_test.lua"
    include "start_all_test.lua"
