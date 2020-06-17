# primer: https://cmake.org/cmake/help/latest/guide/tutorial/index.html
# tho vulkan-samples/app has some interesting stuff

cmake_minimum_required(VERSION 3.10)

project(render_vulkan LANGUAGES C CXX)
project(render_dx11   LANGUAGES C CXX)

# specify the C++ standard
#set(CMAKE_CXX_STANDARD 11)
#set(CMAKE_CXX_STANDARD_REQUIRED True)

# set source root
set(_src_root_path "src")

# grab everything
file(GLOB_RECURSE all_src 
    LIST_DIRECTORIES false
    "${_src_root_path}/*.c*"
    "${_src_root_path}/*.h*"
)
# remove some files which cause link errors
file(
	GLOB_RECURSE exclusions
    LIST_DIRECTORIES false
	# some bits of OpenEXR which define main()s
	"src/contrib/OpenEXR.IlmBase/Half/toFloat.cpp"
	"src/contrib/OpenEXR.IlmBase/Half/eLut.cpp"
	# we only ever need glslang headers
	"src/contrib/glslang/*.c*"
	# moving to third_party glm
	"src/contrib/glm/*.*"
	"src/contrib/glm/detail/*.*"
	"src/contrib/glm/ext/*.*"
	"src/contrib/glm/gtc/*.*"
	"src/contrib/glm/gtx/*.*"
	"src/contrib/glm/simd/*.*"
	)
list(REMOVE_ITEM all_src ${exclusions})
# add windows things
set(all_src_except_win ${all_src})
file(GLOB win_files "resource/*.*" "resource.h")
list(APPEND all_src ${win_files})
# form "source_group"s
# big love https://stackoverflow.com/questions/33808087/cmake-how-to-create-visual-studio-filters
foreach(_source IN ITEMS ${all_src})
    get_filename_component(_source_path "${_source}" PATH)
    string(REPLACE "${CMAKE_SOURCE_DIR}" "" _group_path "${_source_path}")
    string(REPLACE "/" "\\" _group_path "${_group_path}")
    source_group("${_group_path}" FILES "${_source}")
endforeach()

# vulkan specifics
set(vulkan_dir "src/RenderAPI/Vulkan")
set(spirv_dir  "src/contrib/SPIRV-Reflect")
file(
	GLOB_RECURSE vulkan_src
    LIST_DIRECTORIES false
	"${vulkan_dir}/*.c*"
	"${vulkan_dir}/*.h*"
	"${spirv_dir}/*.c*"
	"${spirv_dir}/*.h*")

# dx11 specifics
set(dx11_dir "src/RenderAPI/DX11")
file(
	GLOB_RECURSE dx11_src
    LIST_DIRECTORIES false
	"${dx11_dir}/*.c*"
	"${dx11_dir}/*.h*")

# common_src: remove all platform specifics
set(common_src ${all_src})
list(REMOVE_ITEM common_src ${dx11_src} ${vulkan_src})

# define executables
add_executable(render_vulkan WIN32 ${common_src} ${vulkan_src})
add_executable(render_dx11   WIN32 ${common_src} ${dx11_src})

# add project root as an include directory
include_directories(.)		# for render.rc
include_directories(src)
# for any #pragma lib
#link_directories(src)

# vulkan includes
target_include_directories(render_vulkan PUBLIC $ENV{VULKAN_SDK}/Include/vulkan)
target_include_directories(render_vulkan PUBLIC $ENV{VULKAN_SDK}/Third-Party/Include/glm)
target_include_directories(render_vulkan PUBLIC src/contrib/glslang/Include)
target_link_directories   (render_vulkan PUBLIC $ENV{VULKAN_SDK}/Lib)
target_compile_definitions(render_vulkan PUBLIC -DVULKAN)

# windows (TODO: this should check _WINDOWS or whatever)
add_definitions(-DUNICODE -D_UNICODE)
target_compile_definitions(render_vulkan PUBLIC -D_CRT_SECURE_NO_WARNINGS)
target_compile_definitions(render_dx11   PUBLIC -D_CRT_SECURE_NO_WARNINGS)
#target_include_directories()

# taken from Vulkan-Samples
# Precompiled header macro. Parameters are source file list and filename for pch cpp file.
macro(vulkan_samples_pch SRCS PCHCPP)
  if(MSVC AND CMAKE_GENERATOR MATCHES "^Visual Studio")
    set(PCH_NAME "$(IntDir)\\pch.pch")
    # make source files use/depend on PCH_NAME
    set_source_files_properties(${${SRCS}} PROPERTIES COMPILE_FLAGS "/Yustdafx.h /FIpch.h /Fp${PCH_NAME} /Zm300" OBJECT_DEPENDS "${PCH_NAME}")
    # make PCHCPP file compile and generate PCH_NAME
    set_source_files_properties(${PCHCPP} PROPERTIES COMPILE_FLAGS "/Ycstdafx.h /Fp${PCH_NAME} /Zm300" OBJECT_OUTPUTS "${PCH_NAME}")
    list(APPEND ${SRCS} "${PCHCPP}")
  endif()
endmacro(vulkan_samples_pch)
vulkan_samples_pch(all_src_except_win src/stdafx.cpp)

# wic loader has dependencies on d3dx12
set(wic_loader_src "D:/new_src/render/src/contrib/DirectXTex/src/WICTextureLoader12.cpp")
get_source_file_property(old_flags ${wic_loader_src} COMPILE_FLAGS)
#message("${old_flags}")
set_source_files_properties(${wic_loader_src} COMPILE_FLAGS "${old_flags} -I\"../src/contrib/d3dx12\"")
#get_source_file_property(old_flags ${wic_loader_src} COMPILE_FLAGS)
#message("${old_flags}")

# define output
#message("${CMAKE_SOURCE_DIR}")

foreach(target IN ITEMS vulkan dx11)
	target_link_directories (render_${target} PUBLIC src) # link_direcotries for this above doesn't seem to work

	set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT render_${target})
	#set_property(TARGET MyTarget PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/data")
	set_target_properties(render_${target} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/data")
	#message("foo:${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
	#message("foo:${OUTPUT_NAME}")
	add_custom_command(TARGET render_${target} POST_BUILD
		# i wanted to copy to ${CMAKE_BINARY_DIR}/Debug but i can't figure out how to get the config name
		COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/src/contrib/assimp/lib/debug/assimpd.dll ${CMAKE_SOURCE_DIR}/data
		COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/src/contrib/assimp/lib/release/assimp.dll ${CMAKE_SOURCE_DIR}/data
	)
endforeach()
