project "START_ALL_TEST"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"

    files
    {
        "StartAllTests.cpp",
    }

    targetdir ("%{wks.location}/bin/%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}/tests")

    dependson
    {
        "SHARED_STATE_TESTS",
        "RENDERER_STARTUP_FAILURE_TEST",
        "RENDERER_STARTUP_SUCCESS_TEST",
        "ASSIMP_MODEL_LOADER_TEST",
    }

    filter "system:windows"
        systemversion "latest"
    filter {}
