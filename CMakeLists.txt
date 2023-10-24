# jank: zsdzazdz
cmake_minimum_required(VERSION 3.16)

# create app project
# note: for some reason some of the pre-build in android studio runs
#       with WIN32 defined, and ANDROID isn't defined, so check ANDROID_PLATFORM too
if (ANDROID OR ANDROID_PLATFORM)
	message("building for: android")
	project(render LANGUAGES C CXX) # i should rename this render_android (idk what build consequences that will have)
	set(ALL_PROJECTS render)
	set(VULKAN_PROJECTS render)
    # remove the suffix or we complicate references in both the java and manifest
    set(CMAKE_DEBUG_POSTFIX "")
else()
	message("building for: windows")
	# when you have multiple projects you can't use ${PROJECT_NAME}, take care to foreach() on ALL_PROJECTS
	project(render_vulkan LANGUAGES C CXX)
	project(render_dx11   LANGUAGES C CXX)
	set(ALL_PROJECTS render_vulkan render_dx11)
	set(VULKAN_PROJECTS render_vulkan)
endif()
message("PROJECT_NAME:${PROJECT_NAME}")
message("ALL_PROJECTS:${ALL_PROJECTS}")
message("VULKAN_PROJECTS:${VULKAN_PROJECTS}")

# options
set(USE_ASSIMP ON)
set(USE_CUSTOM_SPRIV ON )	# VulkanSDK now contains SPIRV-Tools and SPIRV-Headers (used by glslang), it's less greif to use them directly (but i'll keep the option)
							# however, without SPIRV-Tools, glslang will disable the optimizer (see "if(NOT TARGET SPIRV-Tools-opt)" in its CMakeLists.txt).
							# regardless ENABLE_OPT isn't defined in our source
set(DEBUG_LOG_SOURCE OFF)

# create output folder
file(MAKE_DIRECTORY output)

# Add path for local cmake scripts
list(APPEND CMAKE_MODULE_PATH
    ${CMAKE_CURRENT_SOURCE_DIR}/bldsys/cmake
    ${CMAKE_CURRENT_SOURCE_DIR}/bldsys/cmake/module)

# used for a couple of things below
if(ANDROID)
	include(android_package)
	# includes
	include_directories(${CMAKE_ANDROID_NDK}/sources/android/native_app_glue)
endif()
#include_directories($ENV{VULKAN_SDK}/include)

# grab everything
set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src)
file(GLOB_RECURSE ALL_SRC
        LIST_DIRECTORIES false
        CONFIGURE_DEPENDS
        "${SRC_DIR}/*.c*"
        "${SRC_DIR}/*.h*"
        )

# vulkan specifics
set(VULKAN_DIR "${SRC_DIR}/RenderAPI/Vulkan")
file(
	GLOB_RECURSE VK_ONLY_FILES
    LIST_DIRECTORIES false
	"${VULKAN_DIR}/*.c*"
	"${VULKAN_DIR}/*.h*")

# dx11 specifics
set(DX11_DIR "${SRC_DIR}/RenderAPI/DX11")
file(
	GLOB_RECURSE DX_ONLY_FILES
    LIST_DIRECTORIES false
	"${DX11_DIR}/*.c*"
	"${DX11_DIR}/*.h*")

# windows specifics
file(
	GLOB_RECURSE WINDOWS_FILES
	LIST_DIRECTORIES false
	"${SRC_DIR}/System/Windows/*.c*"
	"${SRC_DIR}/System/Windows/*.h*"
	"${SRC_DIR}/Tweak/TweakSystem/*.c*"
	"${SRC_DIR}/Tweak/TweakWindow/*.c*"
	"${SRC_DIR}/contrib/DirectXTex/*"
	#"${SRC_DIR}/DemoApplication/*.c*"
	#"${SRC_DIR}/DemoApplication/*.h*"
	)

# android specifics
file(
	GLOB_RECURSE ANDROID_FILES
	LIST_DIRECTORIES false
	"${SRC_DIR}/System/Android/*.c*"
	"${SRC_DIR}/System/Android/*.h*"
	)

# remove some b0rkage
set(EXCLUSIONS
	# some bits of OpenEXR which define main()s
	"${SRC_DIR}/contrib/OpenEXR.IlmBase/Half/toFloat.cpp"
	"${SRC_DIR}/contrib/OpenEXR.IlmBase/Half/eLut.cpp"
	# we only ever need glslang headers
	"${SRC_DIR}/contrib/glm/detail/glm.cpp")
# this needs cleaning up later
if(ANDROID)
	list(APPEND EXCLUSIONS "${SRC_DIR}/RenderAPI/Vulkan/Abstractions/Callstack.cpp")
endif()
if(USE_ASSIMP)
else()
	file(
		GLOB_RECURSE ASSIMP_FILES
		LIST_DIRECTORIES false
		"${SRC_DIR}/Renderer/Loader/AssImp/*.c*"
		"${SRC_DIR}/Renderer/Loader/AssImp/*.h*"
		)
	list(APPEND EXCLUSIONS "${ASSIMP_FILES}")
endif()
list(REMOVE_ITEM ALL_SRC ${EXCLUSIONS})

# add some android bits
if(ANDROID)
	list(APPEND ALL_SRC
		${CMAKE_ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c
		${CMAKE_ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.h
		)
endif()

# windows specifics
if(WIN32)
	file(GLOB WIN_FILES
		"${CMAKE_CURRENT_SOURCE_DIR}/resource/*.*" 
		"${CMAKE_CURRENT_SOURCE_DIR}/resource.h")
	list(APPEND ALL_SRC ${WIN_FILES})
endif()

# add natvis so visual studio shows vec3 in a less mad way
list(APPEND ALL_SRC "${SRC_DIR}/contrib/glm_util/glm.natvis")

# add shaders
if(ANDROID)
	# android studio doesn't like me using LANGUAGE "None"
else()
	file(
		GLOB_RECURSE SHADER_SOURCE
		LIST_DIRECTORIES false
		"${CMAKE_CURRENT_SOURCE_DIR}/data/shaders/*.hlsl"
	)
	list(APPEND ALL_SRC ${SHADER_SOURCE})

	file(
		GLOB_RECURSE MARKDOWN
		LIST_DIRECTORIES false
		"${CMAKE_CURRENT_SOURCE_DIR}/*.md"
	)
	list(APPEND ALL_SRC ${MARKDOWN})

	# idk if this is a valid language, i just want anything to stop it trying to hlsl compile these
	set_source_files_properties(${SHADER_SOURCE} PROPERTIES LANGUAGE "NONE")
endif()

# add third_party/CMakeLists.txt
# ideally this would be in ThirdParty, but that requires creating a (non-source) library afaics
list(APPEND ALL_SRC third_party/CMakeLists.txt)
#set_target_properties("third_party/CMakeLists.txt" PROPERTIES FOLDER "ThirdParty")

# create list of project files (header + source)
set(PROJECT_FILES ${ALL_SRC})

# form "source_group"s
# big love https://stackoverflow.com/questions/33808087/cmake-how-to-create-visual-studio-filters
foreach(_source IN ITEMS ${ALL_SRC})
	#message("creating source_group for ${_source}")
    get_filename_component(_source_path "${_source}" PATH)
	#message("- source_path:${_source_path}")
    string(REPLACE "${CMAKE_CURRENT_SOURCE_DIR}" "" _group_path "${_source_path}")
	#message("- _group_path:${_group_path}")
    string(REPLACE "/" "\\" _group_path "${_group_path}")
	#message("- group:${_group_path} file:${_source}")
    source_group("${_group_path}" FILES "${_source}")
endforeach()

# select target type based on platform
if(ANDROID)
    if(CMAKE_VS_NsightTegra_VERSION)
        list(APPEND PROJECT_FILES ${CMAKE_CURRENT_SOURCE_DIR}/android/AndroidManifest.xml)
    endif()

	list(REMOVE_ITEM PROJECT_FILES ${WINDOWS_FILES})
	list(REMOVE_ITEM PROJECT_FILES ${DX_ONLY_FILES})

    message("calling add_library({${PROJECT_NAME},${PROJECT_FILES})")
    add_library(${PROJECT_NAME} SHARED ${PROJECT_FILES})
else()
	if (DEBUG_LOG_SOURCE)
		message("mappy building ${PROJECT_NAME} with ${PROJECT_FILES}")
	endif()

	list(REMOVE_ITEM PROJECT_FILES ${ANDROID_FILES})

	set(DX_PROJECT_FILES ${PROJECT_FILES})
	set(VK_PROJECT_FILES ${PROJECT_FILES})
	list(REMOVE_ITEM DX_PROJECT_FILES ${VK_ONLY_FILES})
	list(REMOVE_ITEM VK_PROJECT_FILES ${DX_ONLY_FILES})

	add_executable(render_vulkan WIN32 ${VK_PROJECT_FILES})
	add_executable(render_dx11   WIN32 ${DX_PROJECT_FILES})
endif()

if(ANDROID)
	target_link_libraries(${PROJECT_NAME} log android)
endif()

foreach(TARGET IN ITEMS ${ALL_PROJECTS})
	target_include_directories(${TARGET} PUBLIC
			${SRC_DIR}
			${SRC_DIR}/contrib
			${CMAKE_CURRENT_SOURCE_DIR}
			#${CMAKE_CURRENT_BINARY_DIR}
			)
endforeach()

# my preprocessor definitions
foreach(TARGET IN ITEMS ${VULKAN_PROJECTS})
	target_compile_definitions(${TARGET} PUBLIC VULKAN)
endforeach()

if(ANDROID)
    #target_compile_definitions(${PROJECT_NAME} PUBLIC _DEBUG) # fudge, should be using another define really
	target_compile_definitions(${PROJECT_NAME} PUBLIC USE_VOLK) # previously i defined this globally, better to have it just for the project
endif()

if(USE_ASSIMP)
	foreach(TARGET IN ITEMS ${ALL_PROJECTS})
		target_compile_definitions(${TARGET} PUBLIC USE_ASSIMP)
	endforeach()
endif()

if(USE_CUSTOM_SPRIV)
	foreach(TARGET IN ITEMS ${VULKAN_PROJECTS})
		# replicate the define
		target_compile_definitions(${TARGET} PUBLIC ENABLE_OPT)
		# then shim in an include so Spvtools.h's #include "spirv-tools/libspirv.h" doesn't fail'
		target_include_directories(${TARGET} PUBLIC third_party/SPIRV-Tools/include)
	endforeach()
endif()

# windows
if(WIN32)
	# taken from Vulkan-Samples
	# Precompiled header macro. Parameters are source file list and filename for pch cpp file.
	macro(vulkan_samples_pch SRCS PCHCPP)
	  if(MSVC AND CMAKE_GENERATOR MATCHES "^Visual Studio")
		set(PCH_NAME "$(IntDir)\\pch.pch")
		set(EXTRA_FLAGS "/GF") # string pooling
		# make source files use/depend on PCH_NAME
		set_source_files_properties(${${SRCS}} PROPERTIES COMPILE_FLAGS "/Yustdafx.h /FIpch.h /Fp${PCH_NAME} /Zm300 ${EXTRA_FLAGS}" OBJECT_DEPENDS "${PCH_NAME}")
		# make PCHCPP file compile and generate PCH_NAME
		set_source_files_properties(${PCHCPP} PROPERTIES COMPILE_FLAGS "/Ycstdafx.h /Fp${PCH_NAME} /Zm300 ${EXTRA_FLAGS}" OBJECT_OUTPUTS "${PCH_NAME}")
		list(APPEND ${SRCS} "${PCHCPP}")
	  endif()
	endmacro(vulkan_samples_pch)
	set(ALL_SRC_EXCEPT_WIN ${PROJECT_FILES})
	file(GLOB WIN_FILES "resource/*.*" "resource.h")
	list(REMOVE_ITEM ALL_SRC_EXCEPT_WIN ${WIN_FILES})
	vulkan_samples_pch(ALL_SRC_EXCEPT_WIN src/stdafx.cpp)

	#
	foreach(TARGET IN ITEMS ${ALL_PROJECTS})
		target_compile_definitions(${TARGET} PUBLIC -D_CRT_SECURE_NO_WARNINGS -DUNICODE -D_UNICODE)
	endforeach()

	# hopefully we can get rid of these (extra note: 1.3.239.0 needs the second include path for vk_video)
	target_include_directories(render_vulkan PUBLIC $ENV{VULKAN_SDK}/Include/vulkan $ENV{VULKAN_SDK}/Include)
	#target_include_directories(render_vulkan PUBLIC $ENV{VULKAN_SDK}/Third-Party/Include/glm) # currently this is still in contrib, confusingly
	target_link_directories   (render_vulkan PUBLIC $ENV{VULKAN_SDK}/Lib)

	# wic loader has dependencies on d3dx12 (TODO: obviously this path hardcode is bad)
	#message("all_src:${ALL_SRC}")
	set(wic_loader_src "D:/src/render/src/contrib/DirectXTex/src/WICTextureLoader12.cpp")
	get_source_file_property(old_flags ${wic_loader_src} COMPILE_FLAGS)
	#message("WIC:${old_flags}")
	set_source_files_properties(${wic_loader_src} COMPILE_FLAGS "${old_flags} -I\"$(ProjectDir)../src/contrib/d3dx12\"")
	#get_source_file_property(old_flags ${wic_loader_src} COMPILE_FLAGS)
	#message("${old_flags}")
endif()

# add common third_party components
add_subdirectory(third_party)
if(USE_ASSIMP)
	foreach(TARGET IN ITEMS ${ALL_PROJECTS})
		target_include_directories(${TARGET} PUBLIC assimp/include)
		target_link_libraries(${TARGET}
			assimp
		)
	endforeach()
endif()

# add vulkan third_party components
foreach(TARGET IN ITEMS ${VULKAN_PROJECTS})
	message("plap " ${TARGET})
	target_include_directories(${TARGET} PUBLIC third_party/glslang) # qualifying path is a hack for now
	target_link_libraries(${TARGET}
        glslang
        SPIRV                               # deceptively, also part of glslang
        glslang-default-resource-limits     # deceptively, also part of glslang
        )
endforeach()

if(ANDROID)
	target_link_libraries(${PROJECT_NAME} volk) # note: brings in its dependant 'vulkan' (local vulkan headers)
endif()

if(ANDROID)
    set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS "-u ANativeActivity_onCreate")

    if(CMAKE_VS_NsightTegra_VERSION)
        set_property(TARGET ${PROJECT_NAME} PROPERTY ANDROID_GUI ON)
        set_property(TARGET ${PROJECT_NAME} PROPERTY ANDROID_ASSETS_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/../data)
        set_property(TARGET ${PROJECT_NAME} PROPERTY ANDROID_JAVA_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../bldsys/android/java)
    endif()

    # Add packaging project only if not using CMake's toolchain
    if(CMAKE_SYSTEM_VERSION GREATER 1)
        add_android_package_project(
                NAME ${PROJECT_NAME}_package
                DEPENDS ${PROJECT_NAME}
                ASSET_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/../data
                JAVA_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android/java
                RES_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android/res
                MANIFEST_FILE ${CMAKE_CURRENT_SOURCE_DIR}/android/AndroidManifest.xml)
    endif()

    # Sync assets and shaders
    android_sync_folder(PATH ${CMAKE_CURRENT_SOURCE_DIR}/data)
else()
    if(${VKB_SYMLINKS})
        create_symlink(
                NAME ${PROJECT_NAME}
                DIR ${CMAKE_CURRENT_SOURCE_DIR}/../data
                LINK ${CMAKE_CURRENT_BINARY_DIR}/data)

        create_symlink(
                NAME ${PROJECT_NAME}
                DIR ${CMAKE_SOURCE_DIR}/../outputs
                LINK ${CMAKE_CURRENT_BINARY_DIR}/outputs)
    endif()
endif()

if(MSVC)
	foreach(TARGET IN ITEMS ${ALL_PROJECTS}) # mappy add for
		#Set the working directory to the source of the project so developer dont have to
		set_property(TARGET ${TARGET} PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/data") # mappy: added /data

		#Configure output paths
		foreach(CONFIG_TYPE ${CMAKE_CONFIGURATION_TYPES})
			string(TOUPPER ${CONFIG_TYPE} SUFFIX)
			string(TOLOWER ${CONFIG_TYPE} CONFIG_DIR)
			set_target_properties(${TARGET} PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${SUFFIX} ${CMAKE_CURRENT_BINARY_DIR}/bin/${CONFIG_DIR}/${TARGET_ARCH})
			set_target_properties(${TARGET} PROPERTIES LIBRARY_OUTPUT_DIRECTORY_${SUFFIX} ${CMAKE_CURRENT_BINARY_DIR}/lib/${CONFIG_DIR}/${TARGET_ARCH})
			set_target_properties(${TARGET} PROPERTIES ARCHIVE_OUTPUT_DIRECTORY_${SUFFIX} ${CMAKE_CURRENT_BINARY_DIR}/lib/${CONFIG_DIR}/${TARGET_ARCH})
		endforeach()
	endforeach()
endif()

if(MSVC)
	foreach(TARGET IN ITEMS ${ALL_PROJECTS})
		#target_link_directories (render_${target} PUBLIC src) # link_direcotries for this above doesn't seem to work

		#set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT render_${target}) << doesn't make any sense to set both :P
		#set_property(TARGET MyTarget PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/data")
		#set_target_properties(render_${target} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/data")
		#message("foo:${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
		#message("foo:${OUTPUT_NAME}")

		#add_custom_command(TARGET render_${target} POST_BUILD
		#	# i wanted to copy to ${CMAKE_BINARY_DIR}/Debug but i can't figure out how to get the config name
		#	COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/src/contrib/assimp/lib/debug/assimpd.dll ${CMAKE_SOURCE_DIR}/data
		#	COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/src/contrib/assimp/lib/release/assimp.dll ${CMAKE_SOURCE_DIR}/data
		#)
	endforeach()
endif()
