project "ASSIMP_MODEL_LOADER_TEST"
    kind "ConsoleApp"
    language "C++"
    cppdialect "C++20"
    staticruntime "On"

    files
    {
        "AssimpModelLoaderTest.cpp",

        "../Source Files/MeshData.cpp",
        "../Source Files/AssimpMeshConverter.cpp",
        "../Source Files/AssimpModelLoader.cpp",

        "../Header Files/MeshData.h",
        "../Header Files/AssimpMeshConverter.h",
        "../Header Files/AssimpModelLoader.h",
        "../Header Files/ImportedModelData.h",
    }

    targetdir ("%{wks.location}/bin/%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}/tests")
    objdir ("%{wks.location}/bin-int/%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}/tests/%{prj.name}")

    includedirs
    {
        "../Header Files",
        "%{wks.location}/Application/assimp/include",
    }

    libdirs
    {
        "%{wks.location}/Application/assimp/bin/x64",
    }

    links
    {
        "assimp-vc143-mt.lib",
    }

    postbuildcommands
    {
        '{COPY} "%{wks.location}/Application/assimp/bin/x64/assimp-vc143-mt.dll" "%{cfg.targetdir}"',
        		'{COPY} "%{wks.location}/Application/assimp/bin/x64/pugixml.dll" "%{cfg.targetdir}"',
		'{COPY} "%{wks.location}/Application/assimp/bin/x64/zlib1.dll" "%{cfg.targetdir}"',
		'{COPY} "%{wks.location}/Application/assimp/bin/x64/minizip.dll" "%{cfg.targetdir}"',
		'{COPY} "%{wks.location}/Application/assimp/bin/x64/poly2tri.dll" "%{cfg.targetdir}"',
    }

    filter "system:windows"
        systemversion "latest"
    filter {}
