project "RENDERER_STARTUP_SUCCESS_TEST"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"

    defines
    {
        "RENDERER_STARTUP_FAILURE_TESTS",
    }

    files
    {
        "RendererStartupSuccessTest.cpp",

        "../Header Files/SceneCommandQueue.h",
        "../Header Files/D3DMesh.h",
        "../Header Files/MeshData.h",

        "../Source Files/Renderer.cpp",
        "../Source Files/D3DResources.cpp",
        "../Source Files/ImGuiLayer.cpp",
        "../Source Files/Window.cpp",
        "../Source Files/InputQueue.cpp",
        "../Source Files/SceneState.cpp",
        "../Source Files/SceneCommandQueue.cpp",
        "../Source Files/D3DMesh.cpp",
        "../Source Files/MeshData.cpp",

        -- Add the same ImGui core and Win32/DX11 backend .cpp files
        -- used by the application project.

        -- ImGui core
       "../imgui/imgui.cpp",
       "../imgui/imgui_draw.cpp",
       "../imgui/imgui_tables.cpp",
       "../imgui/imgui_widgets.cpp",

       -- Win32 and Direct3D 11 backends
       "../imgui/backends/imgui_impl_win32.cpp",
       "../imgui/backends/imgui_impl_dx11.cpp",
    }

    targetdir ("%{wks.location}/bin/%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}/tests")

    postbuildcommands
    {
        -- Copy the font files to the target directory
        '{MKDIR} "%{cfg.targetdir}/Fonts/opensans"',
        '{COPY} "../Fonts/opensans/OpenSans-SemiBold.ttf" "%{cfg.targetdir}/Fonts/opensans"',
        -- Copy the shader files to the target directory
        '{MKDIR} "%{cfg.targetdir}/Shader"',
        '{COPY} "../Shader/MeshVertexShader.hlsl" "%{cfg.targetdir}/Shader/"',
        '{COPY} "../Shader/MeshPixelShader.hlsl" "%{cfg.targetdir}/Shader/"',
    }

    includedirs
    {
        "../Header Files",
        -- ImGui and backend include paths as the application
        "../imgui",
        "../imgui/backends",
    }

    filter "system:windows"
        systemversion "latest"
        links
        {
            "d3d11",
            "dxgi",
            "d3dcompiler",
        }
    filter {}
