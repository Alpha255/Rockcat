-- RockCat build script
--
-- The target platform is selected through premake's --os argument and defaults to the host:
--   Windows: premake5 vs2026
--   Linux  : premake5 gmake
--   Cross-generate Linux makefiles on Windows: premake5 --os=linux gmake
--
-- Conventions:
--   * Every path uses a premake token. MSBuild variables such as $(SolutionDir) or $(Platform)
--     are not expanded by the gmake generator and would end up verbatim in the makefile.
--   * MSVC-only options (/utf-8, /Zc:char8_t-, warning numbers, pdb path) live in
--     filter { "system:windows" }; their gcc counterparts live in filter { "system:linux" }.
--   * The D3D11/D3D12 backends and the Windows resource script are only generated for Windows.

newoption {
	trigger = "vulkan-sdk",
	value = "PATH",
	description = "Vulkan SDK root directory (Linux defaults to the system path; Windows uses the VK_SDK_PATH environment variable)"
}

newoption {
	trigger = "linux-toolset",
	value = "NAME",
	allowed = {
		{ "wsl2", "Build through WSL 2 (toolset WSL2_1_0)" },
		{ "wsl", "Build through WSL 1 (toolset WSL_1_0)" },
		{ "remote", "Build over SSH on a remote Linux machine (toolset Remote_GCC_1_0)" },
	},
	default = "wsl2",
	description = "How Visual Studio's Linux platform reaches the compiler"
}

local function IsTargeting(TargetSystem)
	if os.istarget then
		return os.istarget(TargetSystem)
	end
	local Target = _OPTIONS["os"] or os.host() or "windows"
	return Target:lower() == TargetSystem:lower()
end

local IsWindows = IsTargeting("windows")
local IsLinux = IsTargeting("linux")

-- Visual Studio can hold both platforms in one solution, so a Linux platform is declared for VS
-- actions. gmake targets exactly one OS, which comes from --os instead.
local IsVsAction = _ACTION ~= nil and _ACTION:lower():find("^vs") ~= nil
local LinuxToolset = "clang-" .. (_OPTIONS["linux-toolset"] or "wsl2")

-- Where the generated project files go. Kept apart so the VS and makefile outputs never overwrite each other.
local ProjectLocation = "./Out/Intermediate/" .. (IsWindows and "VCProjects" or "Makefiles")

workspace "Rockcat"
	location "./"
	configurations { "Debug", "DebugEditor", "Release", "ReleaseEditor" }
	if IsVsAction then
		-- Visual Studio gets a second platform that compiles through WSL2 or SSH with gcc.
		platforms { "x64", "Linux" }
	else
		-- gmake targets exactly one OS, taken from --os.
		platforms { "x64" }
	end
	cppdialect "C++20"
	warnings "Extra"
	targetname "%{prj.name}"
	objdir "./Out/Intermediate"
	targetdir "./Out/Intermediate/%{cfg.platform}/%{cfg.buildcfg}/%{prj.name}"

	-- spdlog is built as its own static library instead of being inlined into every translation unit.
	-- In header-only mode spdlog.h reaches spdlog/details/os-inl.h, which is the one place that includes
	-- windows.h - and with it macros such as CreateWindow, GetEnvironmentVariable or RegisterClass, which
	-- then collide with names of our own wherever windows.h happens to come in first.
	defines { "SPDLOG_COMPILED_LIB" }

	filter { "configurations:Debug" }
		symbols "On"
		optimize "Debug"
		defines { "_DEBUG", "_UNICODE", "UNICODE", "CONFIGURATION=\"_Debug\"", "IMGUI_USE_WCHAR32", "WITH_EDITOR=0" }
	filter { "configurations:DebugEditor" }
		symbols "On"
		optimize "Debug"
		defines { "_DEBUG", "_UNICODE", "UNICODE", "CONFIGURATION=\"_Debug\"", "IMGUI_USE_WCHAR32", "WITH_EDITOR=1" }
	filter { "configurations:Release" }
		optimize "Speed"
		defines { "NDEBUG", "_UNICODE", "UNICODE", "CONFIGURATION=\"_Release\"", "IMGUI_USE_WCHAR32", "WITH_EDITOR=0" }
	filter { "configurations:ReleaseEditor" }
		optimize "Speed"
		defines { "NDEBUG", "_UNICODE", "UNICODE", "CONFIGURATION=\"_Release\"", "IMGUI_USE_WCHAR32", "WITH_EDITOR=1" }

	filter { "system:windows" }
		system "Windows"
		architecture "x64"
		characterset "Unicode"
		dpiawareness "High"
		systemversion "latest"
		multiprocessorcompile "on"
		symbolspath "$(IntDir)$(TargetName).pdb"
		-- /utf-8: use UTF-8 for both the source and the execution character set
		-- /Zc:char8_t-: keep u8"..." as const char* instead of C++20's const char8_t*
		buildoptions { "/utf-8", "/Zc:char8_t-" }
		-- 4996: heavy use of CRT functions marked as unsafe (strcpy, _stricmp, ...)
		-- 5054: plain enums mixed with scoped enum operators
		disablewarnings { "4996", "5054" }

	-- Visual Studio's Linux platform. The toolset name carries the connection type, which is what makes
	-- premake emit <PlatformToolset>WSL2_1_0</PlatformToolset> (or WSL_1_0 / Remote_GCC_1_0) together
	-- with <ApplicationType>Linux</ApplicationType>. Visual Studio then appends " Linux" to the
	-- configuration name, so the solution ends up with Debug|x64 and Debug|Linux.
	filter { "platforms:Linux" }
		system "Linux"
		architecture "x86_64"
		toolset(LinuxToolset)

	filter { "system:linux" }
		-- Matches /Zc:char8_t-: keep u8"..." as char
		buildoptions { "-fno-char8_t" }
		linkoptions { "-pthread" }
		-- xcb is what LinuxWindow and LinuxApplication are written against; dl backs the dynamic
		-- loader the Vulkan RHI resolves its entry points through.
		links { "pthread", "dl", "xcb" }
		-- Matches MSVC's 4996: libstdc++ marks several of the same CRT functions deprecated
		disablewarnings { "deprecated-declarations" }

	filter {}

	-- gmake builds natively, so the connection-carrying toolset names above do not apply: plain clang.
	if not IsVsAction then
		filter { "system:linux" }
			toolset "clang"
		filter {}
	end

	-- The Vulkan SDK search path uses a Lua condition rather than a filter: premake expands
	-- $(VK_SDK_PATH) from the environment at generation time, so inside a filter the Windows path
	-- would leak into the Linux makefile.
	if IsWindows then
		includedirs { "$(VK_SDK_PATH)/Include" }
		libdirs { "$(VK_SDK_PATH)/Lib" }
	elseif _OPTIONS["vulkan-sdk"] then
		includedirs { _OPTIONS["vulkan-sdk"] .. "/include" }
		libdirs { _OPTIONS["vulkan-sdk"] .. "/lib" }
	end

	group "Gear"
		project "Runtime"
			kind "StaticLib"
			language "C++"
			location(ProjectLocation)
			files {
				"./Source/Runtime/**"
			}
			-- The Windows resource script can only be compiled by MSVC
			filter { "system:linux" }
				removefiles { "./Source/Runtime/Application/Windows/**.rc" }
			filter {}
			includedirs {
				"./Source",
				"./Source/Runtime",
				"./Submodules/taskflow",
				"./Submodules/cereal/include",
				"./Submodules/spdlog/include",
				"./Submodules/assimp/build/include",
				"./Submodules/assimp/include",
				"./Submodules/stb",
				"./Submodules/magic_enum/include",
			}
			-- spirv-cross ships with the Vulkan SDK (the Windows import library is already under $(VK_SDK_PATH)/Lib)
			filter { "configurations:Debug or DebugEditor" }
				links { "spirv-cross-core" }
			filter { "configurations:Release or ReleaseEditor" }
				links { "spirv-cross-core" }

		project "Editor"
			filter {}
			kind "StaticLib"
			language "C++"
			location(ProjectLocation)
			files {
				"./Source/Editor/**"
			}
			includedirs {
				"./Source",
				"./Source/Editor",
				"./Source/Runtime",
				"./Source/Runtime/Misc",
				"./Submodules",
				"./Submodules/taskflow",
				"./Submodules/cereal/include",
				"./Submodules/spdlog/include",
				"./Submodules/assimp/build/include",
				"./Submodules/assimp/include",
				"./Submodules/magic_enum/include",
			}
			links {
				"Runtime",
				"imgui",
			}

		group "RHI"
			project "VulkanRHI"
				kind "StaticLib"
				language "C++"
				location(ProjectLocation)
				files {
					"./Source/RHI/Vulkan/**",
				}
				removefiles {
					"./Source/RHI/Vulkan/Documents/**"
				}
				includedirs {
					"./Source",
					"./Source/Runtime",
					"./Submodules",
					"./Submodules/cereal/include",
					"./Submodules/spdlog/include",
					"./Submodules/magic_enum/include",
				}

			-- The D3D backends only exist on Windows
			if IsWindows then
				project "D3D12RHI"
					kind "StaticLib"
					language "C++"
					location(ProjectLocation)
					files {
						"./Source/RHI/D3D/D3D12/**",
						"./Source/RHI/D3D/DXGIInterface.h",
						"./Source/RHI/D3D/DXGIInterface.cpp",
					}
					includedirs {
						"./Source",
						"./Source/Runtime",
						"./Submodules/cereal/include",
						"./Submodules/spdlog/include",
						"./Submodules/magic_enum/include",
					}
					links {
						"d3d12",
						"dxgi"
					}
					-- D3D does not exist on Linux, so the Linux configuration is demoted to a project with no
					-- build step instead of trying to compile D3D sources with gcc.
					filter { "platforms:Linux" }
						kind "None"
						removelinks { "d3d12", "dxgi" }
					filter {}
				project "D3D11RHI"
					kind "StaticLib"
					language "C++"
					location(ProjectLocation)
					files {
						"./Source/RHI/D3D/D3D11/**",
						"./Source/RHI/D3D/DXGIInterface.h",
						"./Source/RHI/D3D/DXGIInterface.cpp",
					}
					includedirs {
						"./Source",
						"./Source/Runtime",
						"./Submodules/cereal/include",
						"./Submodules/spdlog/include",
						"./Submodules/magic_enum/include",
					}
					links {
						"d3d11",
						"dxgi"
					}
					-- Same as D3D12RHI: no build step on Linux.
					filter { "platforms:Linux" }
						kind "None"
						removelinks { "d3d11", "dxgi" }
					filter {}
			end

	group "Submodules"
		project "spdlog"
			kind "StaticLib"
			language "C++"
			location(ProjectLocation)
			-- Built as a library instead of being inlined everywhere: see SPDLOG_COMPILED_LIB above.
			-- Every one of these translation units is needed, they are split so that a sink nobody
			-- asks for is never linked in, which means picking single files out leaves holes:
			-- spdlog.cpp pulls in the registry, which wants the periodic worker from async.cpp, the
			-- default logger wants the colour sinks, and the bundled fmt stops being header only
			-- along with spdlog itself.
			files {
				"./Submodules/spdlog/src/**.cpp",
				"./Submodules/spdlog/include/**.h",
			}
			includedirs {
				"./Submodules/spdlog/include"
			}
			-- The names shown for %l and by level::to_string_view(). They are baked into this
			-- library now, so they have to be defined where spdlog is compiled rather than in a
			-- header some translation units happen to include first.
			defines {
				[[SPDLOG_LEVEL_NAMES={"Trace","Debug","Info","Warning","Error","Critical","Off"}]]
			}

		project "imgui"
			kind "StaticLib"
			language "C++"
			location(ProjectLocation)
			files {
				"./Submodules/imgui/**.h",
				"./Submodules/imgui/**.cpp"
			}
			removefiles {
				"./Submodules/imgui/examples/**",
				"./Submodules/imgui/misc/fonts/**",
				"./Submodules/imgui/misc/freetype/**",
				"./Submodules/imgui/backends/**",
				"./Submodules/imgui/plugins/ImGuiAl/**.cpp"
			}
			includedirs {
				"./Submodules/imgui"
			}

		project "assimp"
			kind "SharedLib"
			location(ProjectLocation)
			targetdir "./Out"
			targetname "%{prj.name}_%{cfg.buildcfg}"
			disablewarnings { "4131", "4127", "4244" }
			files {
				"./Submodules/assimp/**.h",
				"./Submodules/assimp/**.cpp",
				"./Submodules/assimp/**.hpp",
				"./Submodules/assimp/**.c",
				"./Submodules/assimp/**.cc",
			}
			removefiles {
				"./Submodules/assimp/contrib/zlib/contrib/inflate86/**",
				"./Submodules/assimp/code/AssetLib/IFC/IFCReaderGen_4.h",
				"./Submodules/assimp/code/AssetLib/IFC/IFCReaderGen_4.cpp",
				"./Submodules/assimp/code/AssetLib/M3D/**",
				"./Submodules/assimp/code/AssetLib/3MF/**",
				"./Submodules/assimp/contrib/zlib/contrib/**",
				"./Submodules/assimp/test/**",
				"./Submodules/assimp/tools/**",
				"./Submodules/assimp/contrib/gtest/**",
				"./Submodules/assimp/build/CMakeFiles/**",
				"./Submodules/assimp/include/port/AndroidJNI/**",
				"./Submodules/assimp/port/**",
				"./Submodules/assimp/code/AMF/**",
				"./Submodules/assimp/samples/**",
				"./Submodules/assimp/contrib/zip/test/**",
				"./Submodules/assimp/contrib/draco/**",
				"./Submodules/assimp/contrib/googletest/**",
				"./Submodules/assimp/fuzz/**"
			}
			includedirs {
				"./Submodules/assimp/build/include",
				"./Submodules/assimp/build",
				"./Submodules/assimp/include",
				"./Submodules/assimp/code",
				"./Submodules/assimp",
				"./Submodules/assimp/contrib/zlib",
				"./Submodules/assimp/build/contrib/zlib",
				"./Submodules/assimp/contrib/rapidjson/include",
				"./Submodules/assimp/contrib/",
				"./Submodules/assimp/contrib/pugixml/src",
				"./Submodules/assimp/contrib/unzip",
				"./Submodules/assimp/contrib/irrXML",
				"./Submodules/assimp/contrib/openddlparser/include",
				"./Submodules/assimp/contrib/utf8cpp/source"
			}
			-- The option sets differ per platform: Windows builds a DLL, Linux builds the default .so
			filter { "system:windows", "configurations:Debug or DebugEditor" }
				defines {
					"WIN32",
					"_WINDOWS",
					"_DEBUG",
					"WIN32_LEAN_AND_MEAN",
					"ASSIMP_BUILD_DLL_EXPORT",
					"assimp_EXPORTS",
					"_SCL_SECURE_NO_WARNINGS",
					"_CRT_SECURE_NO_WARNINGS",
				}
			filter { "system:windows", "configurations:Release or ReleaseEditor" }
				defines {
					"WIN32",
					"_WINDOWS",
					"NDEBUG",
					"WIN32_LEAN_AND_MEAN",
					"ASSIMP_BUILD_DLL_EXPORT",
					"assimp_EXPORTS",
					"_SCL_SECURE_NO_WARNINGS",
					"_CRT_SECURE_NO_WARNINGS",
				}
			filter { "system:linux" }
				defines {
					"ASSIMP_BUILD_NO_C4D_IMPORTER",
					"ASSIMP_BUILD_NO_USD_IMPORTER",
					"ASSIMP_BUILD_NO_IFC_IMPORTER",
					"ASSIMP_BUILD_NO_VRML_IMPORTER",
					"ASSIMP_BUILD_NO_3MF_IMPORTER",
					"ASSIMP_BUILD_NO_3MF_EXPORTER",
					"ASSIMP_BUILD_NO_M3D_IMPORTER",
					"ASSIMP_BUILD_NO_M3D_EXPORTER",
				}
				linkoptions { "-Wl,-rpath,'$$ORIGIN'" }
			-- Definitions shared by both platforms
			filter { "configurations:Debug or DebugEditor" }
				defines {
					"UNICODE",
					"_UNICODE",
					"ASSIMP_BUILD_NO_C4D_IMPORTER",
					"ASSIMP_BUILD_NO_USD_IMPORTER",
					"ASSIMP_BUILD_NO_IFC_IMPORTER",
					"ASSIMP_BUILD_NO_VRML_IMPORTER",
					"ASSIMP_BUILD_NO_3MF_IMPORTER",
					"ASSIMP_BUILD_NO_3MF_EXPORTER",
					"ASSIMP_BUILD_NO_M3D_IMPORTER",
					"ASSIMP_BUILD_NO_M3D_EXPORTER",
					"MINIZ_USE_UNALIGNED_LOADS_AND_STORES=0",
					"ASSIMP_IMPORTER_GLTF_USE_OPEN3DGC=1",
					"RAPIDJSON_HAS_STDSTRING=1",
					"RAPIDJSON_NOMEMBERITERATORCLASS",
					"OPENDDLPARSER_BUILD",
				}
			filter { "configurations:Release or ReleaseEditor" }
				defines {
					"UNICODE",
					"_UNICODE",
					"ASSIMP_BUILD_NO_C4D_IMPORTER",
					"ASSIMP_BUILD_NO_USD_IMPORTER",
					"ASSIMP_BUILD_NO_IFC_IMPORTER",
					"ASSIMP_BUILD_NO_VRML_IMPORTER",
					"ASSIMP_BUILD_NO_3MF_IMPORTER",
					"ASSIMP_BUILD_NO_3MF_EXPORTER",
					"ASSIMP_BUILD_NO_M3D_IMPORTER",
					"ASSIMP_BUILD_NO_M3D_EXPORTER",
					"MINIZ_USE_UNALIGNED_LOADS_AND_STORES=0",
					"ASSIMP_IMPORTER_GLTF_USE_OPEN3DGC=1",
					"RAPIDJSON_HAS_STDSTRING=1",
					"RAPIDJSON_NOMEMBERITERATORCLASS",
					"OPENDDLPARSER_BUILD",
				}
			filter {}

	group "Applications"
		project "RenderTest"
			kind "WindowedApp"
			language "C++"
			location(ProjectLocation)
			targetname "%{prj.name}_%{cfg.buildcfg}"
			targetdir "./Out"
			files {
				"./Source/Applications/RenderTest/**",
			}
			includedirs {
				"./Source",
				"./Source/Runtime",
				"./Submodules",
				"./Submodules/cereal/include",
				"./Submodules/taskflow",
				"./Submodules/spdlog/include",
				"./Submodules/magic_enum/include",
			}
			-- Static libraries do not resolve anything themselves, so the single executable that pulls
			-- them in is the only place spdlog has to be named.
			links {
				"Runtime",
				"Editor",
				"VulkanRHI",
				"spdlog",
				"imgui",
				"assimp",
			}
			-- The D3D backends only exist on Windows
			filter { "system:windows" }
				files { "./Source/Runtime/Application/Windows/Resource.rc" }
				-- links { "D3D12RHI", "D3D11RHI" }
			filter {}
			vpaths {
				["Resource"] = {
				},
				[""] = {
					"./Source/Applications/RenderTest/**",
				}
			}
