project "SHARED_STATE_TEST"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"

    files
    {
        "SharedStateTests.cpp",
        "../Source Files/InputQueue.cpp",
        "../Source Files/SceneState.cpp",
        "../Header Files/InputQueue.h",
        "../Header Files/SceneState.h",
    }

    includedirs
    {
        "../Header Files",
    }

    filter "system:windows"
        systemversion "latest"
    filter {}
