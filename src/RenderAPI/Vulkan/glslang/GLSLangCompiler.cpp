// largely taken from https://forestsharp.com/glslang-cpp/ and c-ified

#include "stdafx.h"
#include "GLSLangCompiler.h"
#include <glslang/public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>
#include <StandAlone/DirStackFileIncluder.h>
#include <StandAlone/ResourceLimits.h> // default limits are fine
#include <string.h>
#include "System/Log.h"
#include "System/crc32.h"

// to build the libs for your current compiler
// - see $(VULKANSDK)/glslang/README.me and follow the windows install notes
// - you will need python (also: in your PATH), cmake, git bash
// - SOURCE_DIR=<directory_of_glslang> # tbh, i could have set the path to contrib
// - BUILD_DIR=$(SOURCE_DIR)/mappy
// - for x64, i replaced the cmake commandline with: cmake $SOURCE_DIR -DCMAKE_INSTALL_PREFIX="$(pwd)/install" -G "Visual Studio 14 2015 Win64"
//   if you supply an invalid compiler string, it will list supported compilers
// - build, per instructions
// - copy mappy/install subdir to src/contrib/glslang/
// - then copy bin/*.dll to data/
// otherwise, if you're on vs2017
// - as hinted at in referred to from C:\VulkanSDK\1.1.85.0\glslang\README.md
// - https://github.com/KhronosGroup/glslang/releases
// - repath include and libs accordingly
#pragma comment(lib, "glslangd.lib")
#pragma comment(lib, "SPIRVd.lib")
// idk how i'm obliged to pull in all this
#pragma comment(lib, "SPIRV-Toolsd.lib")
#pragma comment(lib, "SPIRV-Tools-linkd.lib")
#pragma comment(lib, "SPIRV-Tools-optd.lib")
#pragma comment(lib, "SPIRV-Tools-sharedd.lib")
#pragma comment(lib, "glslang-default-resource-limitsd.lib") // copied in from StandAlone/Debug
#pragma comment(lib, "HLSLd.lib")
#pragma comment(lib, "OSDependentd.lib")
#pragma comment(lib, "OGLCompilerd.lib")

#define FORCE_HLSL

bool glslangInitialized;

// TODO: reuse, exists elsewhere
static char* LoadFile(const char* name, size_t& size)
{
    FILE* fin;
    char* buf = nullptr;

    errno_t error = fopen_s(&fin, name, "rb");
    if (!error)
    {
        fseek(fin, 0, SEEK_END);
        size = ftell(fin);
        rewind(fin);

        buf = new char[size];
        fread(buf, 1, size, fin);

        fclose(fin);
    }

    return buf;
}

std::string GetFilePath(const std::string& str)
{
    size_t found = str.find_last_of("/\\");
    return str.substr(0, found);
    //size_t FileName = str.substr(found+1);
}

const char* GetSuffix(const char* path)
{
    return strrchr(path, '.');
}

EShLanguage GetShaderStage(const char* stage)
{
    if (!strcmp(stage,"vert"))
        return EShLangVertex;
    else if (!strcmp(stage, "tesc"))
        return EShLangTessControl;
    else if (!strcmp(stage, "tese"))
        return EShLangTessEvaluation;
    else if (!strcmp(stage, "geom"))
        return EShLangGeometry;
    else if (!strcmp(stage, "frag"))
        return EShLangFragment;
    else if (!strcmp(stage, "comp"))
        return EShLangCompute;
    else
    {
        assert(0 && "Unknown shader stage");
        return EShLangCount;
    }
}

char* CompileGLSL(const CompileOptions& compileOptions, size_t& size)
{
    const char* filename = compileOptions.filename;

    if (!glslangInitialized)
    {
        glslang::InitializeProcess();
        glslangInitialized = true;
    }

    // loading
    size_t fileSize;
    const char* bytes = LoadFile(filename, fileSize);
    assert(bytes);

    const char* stage = GetSuffix(filename);
    assert(stage);
    stage++;
    EShLanguage ShaderType = compileOptions.language;//GetShaderStage(stage);

    // glslang setup
    glslang::TShader Shader(ShaderType);
    Shader.setStringsWithLengths(&bytes, (int*)&fileSize, 1); // setStringsWithLengths() would avoid
    Shader.setPreamble(compileOptions.definesString);
#ifdef FORCE_HLSL
    Shader.setEntryPoint("main"); // TODO: crufty hardcode
#endif

    int ClientInputSemanticsVersion = 100; // maps to, say, #define VULKAN 100
    glslang::EShTargetClientVersion VulkanClientVersion = glslang::EShTargetVulkan_1_0;
    glslang::EShTargetLanguageVersion TargetVersion = glslang::EShTargetSpv_1_0;

#ifdef FORCE_HLSL
    Shader.setEnvInput(glslang::EShSourceHlsl, ShaderType, glslang::EShClientVulkan, ClientInputSemanticsVersion);
#else
    Shader.setEnvInput(glslang::EShSourceGlsl, ShaderType, glslang::EShClientVulkan, ClientInputSemanticsVersion);
#endif
    Shader.setEnvClient(glslang::EShClientVulkan, VulkanClientVersion);
    Shader.setEnvTarget(glslang::EShTargetSpv, TargetVersion);

    TBuiltInResource Resources;
    Resources = glslang::DefaultTBuiltInResource;
#ifdef FORCE_HLSL
    EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules | EShMsgReadHlsl);
#else
    EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules);
#endif

    const int DefaultVersion = 100;

    // preprocess
    DirStackFileIncluder Includer;

    std::string Path = GetFilePath(filename);
    Includer.pushExternalLocalDirectory(Path);

    // 
    std::string PreprocessedGLSL;
    if (!Shader.preprocess(&Resources, DefaultVersion, ENoProfile, false, false, messages, &PreprocessedGLSL, Includer))
    {
        Log("GLSL Preprocessing Failed for: %s\n", filename);
        Log("%s\n", Shader.getInfoLog());
        Log("%s\n", Shader.getInfoDebugLog());
        assert(false);

        // TODO: somehow return invalid
    }

    const char* PreprocessedCStr = PreprocessedGLSL.c_str();
    Shader.setStrings(&PreprocessedCStr, 1);

    // Compilation
    if (!Shader.parse(&Resources, 100, false, messages))
    {
        Log("GLSL Parsing Failed for: %s\n", filename);
        Log("%s\n", Shader.getInfoLog());
        Log("%s\n", Shader.getInfoDebugLog());

        OutputDebugStringA(PreprocessedCStr);//Log("%s\n", PreprocessedCStr);

        assert(false);
        // TODO: somehow return invalid
    }

    glslang::TProgram Program;
    Program.addShader(&Shader);

    if (!Program.link(messages))
    {
        Log("GLSL Linking Failed for: %s\n", filename);
        Log("%s\n", Shader.getInfoLog());
        Log("%s\n", Shader.getInfoDebugLog());

        assert(false);
        // TODO: somehow return invalid
    }

    // SpirV convert
    std::vector<unsigned int> SpirV;
    spv::SpvBuildLogger logger;
    glslang::SpvOptions spvOptions;
    glslang::GlslangToSpv(*Program.getIntermediate(ShaderType), SpirV, &logger, &spvOptions);

    // copy out to c buffer
    size = SpirV.size() * sizeof(unsigned int);
    char* buffer = new char[size];

    if (buffer)
        memcpy(buffer, SpirV.data(), size);

    return buffer;
}