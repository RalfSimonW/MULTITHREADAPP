include "./vendor/premake/premake_customization/solution_items.lua"

workspace "ApplicationSolution"
	architecture "x86_64"
	startproject "Application"

	configurations
	{
		"Debug",
		"Release",
		"Dist"
	}

	solution_items
	{
		".editorconfig"
	}

	flags
	{
		"MultiProcessorCompile"
	}

outputdir = "%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}"

group "Dependencies"
	include "vendor/premake"
group ""

group "Core"
include "Application"
group ""

group "Tests"
include "Application/Tests"
group ""
