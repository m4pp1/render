# portions from https://github.com/KhronosGroup/Vulkan-Samples
project(third_party LANGUAGES C CXX)

# SPIRV-Tools needs SPIRV-Headers
add_subdirectory(SPIRV-Headers)
set_property(TARGET install-headers PROPERTY FOLDER "ThirdParty/SPIRV-Headers")
set_property(TARGET SPIRV-Headers-example PROPERTY FOLDER "ThirdParty/SPIRV-Headers")

# SPIRV-Tools: we 100% need this (and we need it before glslang) if we want glslang's ENABLE_OPT to work
set(SPIRV_SKIP_EXECUTABLES ON)# CACHE BOOL "Skip building the executable and tests along with the library" FORCE)
add_subdirectory(SPIRV-Tools)
set_property(TARGET spirv-tools-build-version PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spirv-tools-header-DebugInfo PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spirv-tools-header-OpenCLDebugInfo100 PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spv-tools-cldi100 PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spv-tools-debuginfo PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spv-tools-spv-amd-gs PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spv-tools-spv-amd-sb PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spv-tools-spv-amd-sevp PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spv-tools-spv-amd-stm PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET SPIRV-Tools PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET SPIRV-Tools-link PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET SPIRV-Tools-opt PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET SPIRV-Tools-reduce PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET SPIRV-Tools-shared PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spirv-tools-vimsyntax PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET enum_string_mapping PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET extinst_tables PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET core_tables PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spirv-tools-pkg-config PROPERTY FOLDER "ThirdParty/SPIRV-Tools")
set_property(TARGET spirv-tools-shared-pkg-config PROPERTY FOLDER "ThirdParty/SPIRV-Tools")

# glslang
set(ENABLE_HLSL ON) # seems more reliable than using option
set(ENABLE_OPT ON)
set(ENABLE_GLSLANG_BINARIES OFF)

#option(ENABLE_SPVREMAPPER OFF)
#option(ENABLE_GLSLANG_BINARIES OFF)
#option(ENABLE_HLSL ON)        # mappy toggled, cause i massively need these!
#option(ENABLE_OPT ON)         # mappy toggled, cause i massively need these!
#option(BUILD_TESTING OFF)
#option(BUILD_EXTERNAL OFF)

add_subdirectory(glslang)

if (NOT TARGET glslang-default-resource-limits)
    add_library(glslang-default-resource-limits
                glslang/StandAlone/ResourceLimits.cpp)

    set_property(TARGET glslang-default-resource-limits PROPERTY FOLDER "ThirdParty")
    
    target_include_directories(glslang-default-resource-limits
                                PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/glslang/StandAlone)
endif()

if(NOT MSVC)
    target_compile_options(glslang PRIVATE
        "-Wno-logical-op-parentheses"
        "-Wno-unused-parameter")

    target_compile_options(SPIRV PRIVATE
        "-Wno-logical-op-parentheses"
        "-Wno-unused-parameter")
endif()

# mappy tweaked folders
set_property(TARGET glslang PROPERTY FOLDER "ThirdParty/GLSLang")
set_property(TARGET OGLCompiler PROPERTY FOLDER "ThirdParty/GLSLang")
set_property(TARGET OSDependent PROPERTY FOLDER "ThirdParty/GLSLang")
set_property(TARGET SPIRV PROPERTY FOLDER "ThirdParty/GLSLang")
# mappy: additions
set_property(TARGET HLSL PROPERTY FOLDER "ThirdParty/GLSLang")
set_property(TARGET glslang-default-resource-limits PROPERTY FOLDER "ThirdParty/GLSLang")
set_property(TARGET SPVRemapper PROPERTY FOLDER "ThirdParty/GLSLang")
#set_property(TARGET glslangValidator PROPERTY FOLDER "ThirdParty/GLSLang")
#set_property(TARGET spirv-remap PROPERTY FOLDER "ThirdParty/GLSLang")
# mappy: these shouldn't really even be there (surely we can disable them?)
set_property(TARGET Continuous PROPERTY FOLDER "ThirdParty/GLSLang/Tests")
set_property(TARGET Experimental PROPERTY FOLDER "ThirdParty/GLSLang/Tests")
set_property(TARGET Nightly PROPERTY FOLDER "ThirdParty/GLSLang/Tests")
set_property(TARGET NightlyMemoryCheck PROPERTY FOLDER "ThirdParty/GLSLang/Tests")

# vulkan
# without this block we will just use the ndk vulkan it seems
if (ANDROID) # for now, keep this android only and i'll use stock sdk for windows
	add_library(vulkan INTERFACE)
	set(VULKAN_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/vulkan/include)
	target_sources(vulkan INTERFACE ${VULKAN_INCLUDE_DIR}/vulkan/vulkan.h)
	target_include_directories(vulkan INTERFACE ${VULKAN_INCLUDE_DIR})

	target_compile_definitions(vulkan INTERFACE VK_NO_PROTOTYPES)

	if(ANDROID)
		target_compile_definitions(vulkan INTERFACE VK_USE_PLATFORM_ANDROID_KHR)
	elseif(WIN32)
		target_compile_definitions(vulkan INTERFACE VK_USE_PLATFORM_WIN32_KHR)
	elseif(APPLE)
		target_compile_definitions(vulkan INTERFACE VK_USE_PLATFORM_MACOS_MVK)
	elseif(UNIX)
		# See whether X11 is available. If not, fall back to direct-to-display mode.
		find_package(X11 QUIET)
		if (X11_FOUND)
			target_compile_definitions(vulkan INTERFACE VK_USE_PLATFORM_XCB_KHR)
		else()
			set(DIRECT_TO_DISPLAY TRUE)
			set(DIRECT_TO_DISPLAY TRUE PARENT_SCOPE)
			target_compile_definitions(vulkan INTERFACE VK_USE_PLATFORM_DISPLAY_KHR)
		endif()
	endif()
endif()

# volk
if(ANDROID) # don't see any benefit to using this on windows
	set(VOLK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/volk")
	set(VOLK_FILES
			"${VOLK_DIR}/volk.c"
			"${VOLK_DIR}/volk.h")

	add_library(volk STATIC ${VOLK_FILES})

	target_link_libraries(volk PUBLIC vulkan)

	target_include_directories(volk PUBLIC ${VOLK_DIR})

	set_property(TARGET volk PROPERTY FOLDER "ThirdParty")
endif()


# assimp
# again, you'd think you use option, but set seems better
# also derp: you need to actually target_link_libraries...assimp in the root makefile
if(USE_ASSIMP)
	set(ASSIMP_BUILD_TESTS OFF)
	set(ASSIMP_BUILD_ASSIMP_TOOLS OFF) # not sure what these are
	add_subdirectory(assimp)

	set_property(TARGET assimp PROPERTY FOLDER "ThirdParty/AssImp")
	if(WIN32)
		set_property(TARGET UpdateAssimpLibsDebugSymbolsAndDLLs PROPERTY FOLDER "ThirdParty/AssImp")
		set_property(TARGET zlib PROPERTY FOLDER "ThirdParty/AssImp")
		set_property(TARGET zlibstatic PROPERTY FOLDER "ThirdParty/AssImp")
	endif()
	set_property(TARGET IrrXML PROPERTY FOLDER "ThirdParty/AssImp")
	set_property(TARGET uninstall PROPERTY FOLDER "ThirdParty/AssImp")
endif()
