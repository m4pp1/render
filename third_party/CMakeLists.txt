# https://stackoverflow.com/questions/45092198/cmake-how-do-i-change-properties-on-subdirectory-project-targets <3
set_property(GLOBAL PROPERTY USE_FOLDERS TRUE)

function(get_all_targets _result _dir)
    get_property(_subdirs DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)
    foreach(_subdir IN LISTS _subdirs)
        get_all_targets(${_result} "${_subdir}")
    endforeach()
    get_property(_sub_targets DIRECTORY "${_dir}" PROPERTY BUILDSYSTEM_TARGETS)
    set(${_result} ${${_result}} ${_sub_targets} PARENT_SCOPE)
endfunction()

function(add_subdirectory_with_folder _folder_name _folder)
    add_subdirectory(${_folder} ${ARGN})
    get_all_targets(_targets "${_folder}")
    foreach(_target IN LISTS _targets)
        set_target_properties(
            ${_target}
            PROPERTIES FOLDER "${_folder_name}"
        )
    endforeach()
endfunction()

# portions from https://github.com/KhronosGroup/Vulkan-Samples
project(third_party LANGUAGES C CXX)

# conditionally build these (see main CMakeLists)
# when updating SPIRV-Tools: 
# - use git tag and pick a version, generally based on the sdk you are installing
# - it'll update DEPS file, git checkout SPIRV-Headers to this version
# - if in doubt clean these subdirs from SPIRV-Tools adn SPIRV-Headers: 
#   CMakeFiles/ generated/ *.vcxproj;*.vcxproj.filters;*.sln;*.inc;*.h;*.cmake;*.pc cmake_install.cmake
if (USE_CUSTOM_SPRIV)
	# SPIRV-Tools needs SPIRV-Headers
	add_subdirectory_with_folder("ThirdParty/SPIRV-Headers" SPIRV-Headers)

	# SPIRV-Tools: we 100% need this (and we need it before glslang) if we want glslang's ENABLE_OPT to work
	set(SPIRV_SKIP_EXECUTABLES ON)# CACHE BOOL "Skip building the executable and tests along with the library" FORCE)
	add_subdirectory_with_folder("ThirdParty/SPIRV-Tools" SPIRV-Tools)
endif()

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

add_subdirectory_with_folder("ThirdParty/glslang" glslang)

if (NOT TARGET glslang-default-resource-limits)
    add_library(glslang-default-resource-limits
                glslang/StandAlone/ResourceLimits.cpp)

    set_property(TARGET glslang-default-resource-limits PROPERTY FOLDER "ThirdParty/glslang")
    
    target_include_directories(glslang-default-resource-limits
                                PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/glslang/StandAlone ${CMAKE_CURRENT_SOURCE_DIR}/glslang)
endif()

if(NOT MSVC)
    target_compile_options(glslang PRIVATE
        "-Wno-logical-op-parentheses"
        "-Wno-unused-parameter")

    target_compile_options(SPIRV PRIVATE
        "-Wno-logical-op-parentheses"
        "-Wno-unused-parameter")
endif()

# vulkan (really doesn't feel like this should be here)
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
	set(ASSIMP_BUILD_TESTS        OFF  CACHE BOOL "" FORCE)
	set(ASSIMP_BUILD_ASSIMP_TOOLS OFF  CACHE BOOL "" FORCE) # not sure what these are
    set(ASSIMP_BUILD_ZLIB         TRUE CACHE BOOL "" FORCE) # seems new since updating assimp

	add_subdirectory_with_folder("ThirdParty/AssImp" assimp)
endif()
