// largely taken from https://forestsharp.com/glslang-cpp/ and c-ified << now deceased :(

#include "stdafx.h"
#include "GLSLangCompiler.h"
#include <glslang/Public/ShaderLang.h>
#include <SPIRV/GlslangToSpv.h>
#include "StandAlone/DirStackFileIncluder.h"
#include "glslang/Public/ResourceLimits.h" // default limits are fine
#include <string.h>
#include "System/Log.h"
#include "System/crc32.h"
#include "System/FileSystem.h"
#include <iostream>
#include <sstream>
#include "RenderAPI/Vulkan/Abstractions/VulkanDebug.h"

// use the cache
// note: unless FORCE_SHADER_CACHE is defined, we'll still run the preprocessor and check the results match,
//       so you don't need to delete the cache if you change hlsl
#define USE_SHADER_CACHE

/* - manually preprocessing seems to break the compilation process and seems to be the cause of duplicated copies of the code in my shaders
 * - the comment by TShader::preprocess() actually hints there might be problems
 *      // NOTE: Doing just preprocessing to obtain a correct preprocessed shader string
 *      // is not an officially supported or fully working path.
 * - i was able to find an alternate .parse() which lets you pass in the 'includer' (thereby skipping the preprocess step)
 * - however, my shader cache relies on the preprocessed output to build it's hash, so i still need to run preprocessing,
 *   so i instead created a duplicated TShader to do that in
 * 
 * reference
 * - a functional reference version of hlsl in vulkan under renderdoc is referenced here
 *   https://www.khronos.org/assets/uploads/developers/presentations/Source-level_Shader_Debugging_in_Vulkan_with_RenderDoc_VULOCT2022.pdf
 * - these use sascha's code
 *   https://github.com/SaschaWillems/Vulkan/tree/master/examples/deferredshadows
 * - the hlsl versions were created by a google engineer, they work fine
 *   https://github.com/SaschaWillems/Vulkan/blob/master/data/shaders/hlsl/deferredshadows/deferred.frag
 * - run the sample with --shaders hlsl
 * 
 * sanity check
 * - i initially tried loading hand-compiled .spv files, using both
 *      dxc -spirv -Tvs_6_1 -Emain -Zi data\shaders\TEST_CopyVertex.hlsl -Fo data\shaders\TEST_CopyVertex.hlsl.spv
 *      glslangvalidator -D -g --client vulkan100 --target-env vulkan1.0 -e main --target-env vulkan1.0 -S vert -o data\shaders\TEST_CopyVertex.hlsl.spv data\shaders\TEST_CopyVertex.hlsl
 * - support can easily be patched in here, this gave working debug information in renderdoc
 * - we can pass my temp/ShaderCache/.cache files to spirv-dis (provided the header is removed), 
 *   which further proved i had problems with the embedded source (either missing, or duped)
 */
#define WORKAROUND_PREPROCESS_USING_SEPARATE_SHADER

// force use of cache, eg. release builds might not want to link the shader compiler
//#define FORCE_SHADER_CACHE

// obviously you need to disable USE_SHADER_CACHE to test
//#define DEBUG_DISABLE_OPTIMISE

// helps catch excessive quantity of shader creation
//#define DEBUG_LOG_GLSL

// when using includes renderdoc shader editor doesn't list the main file for some reason.
// also, when you compile it only includes a subset of the files in the 'shader_input' temp file it generates.
// forcing the main file as an include seems to workaround this.
// edit: 
// - i stripped this down to the minimum and renderdoc dies when i introduce and reference a second cbuffer,
//   looking at the source it's just getting VK_ERROR_DEVICE_LOST, which it's occasionally able to report.
//   i upgraded glslang from Vulkan-Samples (which now seems to include SPIRV-Headers and SPIRV-Tools 
//   in the glslang folder itself) to the point where we compile (though i think it lost ENABLE_OPT)
//   but the situation doesn't improve.
//   if you build without EShMsgDebugInfo it is now able to produce source you can edit, but it's glsl.
//   enabling EShMsgDebugInfo we see source again, this doesn't compile - as it has a load of repeated
//   junk on the end, delete that and it hangs as above.
// - unless renderdoc can resolve the device error, or i can get shader editing working in an earlier version
//   then probably ditch glslang and use dxc as it has public libs now, android would have to use shaderc
//   as described here https://developer.android.com/ndk/guides/graphics/shader-compilers
//   which does also appear to support hlsl
// - i'm assuming the renderdoc crash issue came in with https://github.com/baldurk/renderdoc/releases/tag/v1.23
//   which looks like it had some hefty changes for NonSemantic.Shader.DebugInfo.100
//#define WORKAROUND_RENDERDOC_SHADER_EDIT

#ifdef FORCE_SHADER_CACHE
    #ifndef USE_SHADER_CACHE
        #error USE_SHADER_CACHE must be defined
    #endif
#else
    #if 0 // we now use third_party/ which does this for us
    // to build the libs for your current compiler
    // - see $(VULKANSDK)/glslang/README.me and follow the windows install notes
    // - you will need python (also: in your PATH), cmake, git bash
    // - original
    //   - open git bash
    //   - cd ${VULKAN_SDK}
    //   -  cd glslang
    //   - SOURCE_DIR=$(pwd)
    //   - for x64, i replaced the cmake commandline with: cmake $SOURCE_DIR -DCMAKE_INSTALL_PREFIX="$(pwd)/install" -G "Visual Studio 14 2015 Win64"
    //     if you supply an invalid compiler string, it will list supported compilers
    // - new, for building from glslang latest
    //   - open a cmd shell
    //   - git clone it
    //   - cd glslang
    //   - run: python update_glslang_sources.py # if you do not get output, see per https://stackoverflow.com/questions/56974927/permission-denied-trying-to-run-python-on-windows-10
    //                                           # per answer: type "manage app execution aliases" into the Windows search prompt and disable the store versions of Python altogether.
    //   - mkdir build
    //   - cd build
    //   - cmake .. -DCMAKE_INSTALL_PREFIX="d:\new_src\glslang\glslang\build\install" -G "Visual Studio 14 2015 Win64"
    // - open glslang.sln
    // - check it has x64 targets!
    // - build INSTALL project in Debug and Release
    // - copy install to src/contrib/glslang
    // - copy Standalone/[Debug|Release]/glslang-default-resource-limits[d].lib to src/contrib/glslang/lib/
    // - then copy install/bin/*.dll to data/
    // - at some point after 1.1.130, vulkansdk doesn't ship with glslang includes, so copy glslang/Standalone to src/contrib/glslang/Standalone
    // otherwise, if you're on vs2017
    // - as hinted at in referred to from C:\VulkanSDK\1.1.85.0\glslang\README.md
    // - https://github.com/KhronosGroup/glslang/releases
    // - repath include and libs accordingly

    #ifdef _DEBUG
        #define BUILD_SUFFIX "d"
    #else
        #define BUILD_SUFFIX
    #endif

    #pragma comment(lib, "contrib/glslang/lib/glslang" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/SPIRV" BUILD_SUFFIX ".lib")
    // idk how i'm obliged to pull in all this
    #pragma comment(lib, "contrib/glslang/lib/SPIRV-Tools" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/SPIRV-Tools-link" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/SPIRV-Tools-opt" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/SPIRV-Tools-shared" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/glslang-default-resource-limits" BUILD_SUFFIX ".lib") // copied in from StandAlone/<config>
    #pragma comment(lib, "contrib/glslang/lib/HLSL" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/OSDependent" BUILD_SUFFIX ".lib")
    #pragma comment(lib, "contrib/glslang/lib/OGLCompiler" BUILD_SUFFIX ".lib")
    #endif

    #define FORCE_HLSL

    bool glslangInitialized;
#endif

// TODO: reuse, exists elsewhere
static char* LoadFile(const char* name, size_t& size)
{
    FILE* fin = fopen(name, "rb"); // TODO: possibly move this to System/
    char* buf = nullptr;

    if (fin)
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
}

std::string GetFileName(const std::string& str)
{
    size_t found = str.find_last_of("/\\");
    return str.substr(found+1);
}

const char* GetSuffix(const char* path)
{
    return strrchr(path, '.');
}

#ifdef USE_SHADER_CACHE
typedef RollingCRC  THasher;
typedef uint32_t    THashType;

namespace ShaderCache
{
    const char* Path = "ShaderCache/";

    THashType CRCCompileOptions(const CompileOptions& compileOptions)
    {
        THasher crc;
        crc.Add(compileOptions.filename);
        crc.Add(compileOptions.language);
        crc.Add(compileOptions.definesString);
        crc.Add(compileOptions.entryPoint);
        crc.Add(compileOptions.optimise);
        crc.Add(compileOptions.debug);
        return crc.Get();
    }

    char* Load(const THashType optionsHash, size_t& size, THashType& preprocHash)
    {
        char filename[256];
        sprintf(filename, "%s%s%x.cache", FileSystem::GetTempPath().c_str(), Path, optionsHash);

        char* buffer = nullptr;
        FILE* fin = fopen(filename, "rb"); // TODO: annoying this can't shader LoadFile(), but return value complicates
        if (fin)
        {
            fseek(fin, 0, SEEK_END);
            size = ftell(fin);
            rewind(fin);

            if (size >= sizeof(preprocHash))
            {
                fread(&preprocHash, sizeof(preprocHash), 1, fin);
                size -= sizeof(preprocHash);

                buffer = new char[size];
                fread(buffer, size, 1, fin);
            }

            fclose(fin);
        }

        return buffer;
    }

    void Save(const THashType optionsHash, const THashType preprocHash, char* buffer, const size_t size)
    {
        char filename[512];
        sprintf(filename, "%s%s", FileSystem::GetTempPath().c_str(), Path);

        FileSystem::CreateDirectory(filename);
        sprintf(filename + strlen(filename), "%x.cache", optionsHash);

        FILE* fout = fopen(filename, "wb");
        if (fout)
        {
            fwrite(&preprocHash, sizeof(preprocHash), 1, fout);
            fwrite(buffer, size, 1, fout);
            fclose(fout);
        }
        else
        {
            std::string cwd = FileSystem::GetCWD();
            assert(false);
        }
    }
}

#endif

#ifdef DEBUG_LOG_GLSL
int gNumCompile = 0;
#endif

void LogHLSL(const char* PreprocessedCStr, const bool skipBlankLines = true)
{
    char* c = const_cast<char*>(PreprocessedCStr);
    while(1)
    {
        char* end = strchr(c, '\n');

        if (end) 
            *end = 0;

        if (end != c || !skipBlankLines)
            Log("%s\n", c);

        if (end)
            *end = '\n';
        else
            break;

        c = end + 1;
    }
}

void LogDisassembly(const std::vector<unsigned int>& SpirV)
{
#ifdef ENABLE_OPT // request and dump disassembly
    #if defined(WIN32) && 1 // std::cout isn't visible in non-console win32 apps unless you also create a console window (see WindowsApplication.cpp)
        // write to a memory buffer
        std::stringstream membuf;
        glslang::SpirvToolsDisassemble(membuf, SpirV);
        // dump it, using the HLSL dumper above (which avoids Log() and OutputDebugStringA() string length limitations)
        LogHLSL(membuf.str().c_str(), false);
    #else
        glslang::SpirvToolsDisassemble(std::cout, SpirV);
    #endif
#endif
}

char* CompileGLSL(const CompileOptions& compileOptions, size_t& size)
{
#ifdef DEBUG_LOG_GLSL
    Log("CompileGLSL Prreproces(%s)\n", compileOptions.filename);
    gNumCompile++;
#endif

    enum CompileFlags
    {
        CompileFlag_MergeTextureSamplers = 0x0001, // search EShTexSampTransUpgradeTextureRemoveSampler elsewhere, this turns out not to be helpful currently
    } compileFlags = (CompileFlags)0;

#ifdef USE_SHADER_CACHE
    THashType cachedPreprocHash;
    THashType compileOptionsCRC = ShaderCache::CRCCompileOptions(compileOptions);
    char* cachedShader = ShaderCache::Load(compileOptionsCRC, size, cachedPreprocHash);

    #ifdef FORCE_SHADER_CACHE // if forced, we'll use the cache, otherwise we'll rerun the preprocessor, then compare its output
    if (cache)
        return cachedShader;
    #endif
#endif

#ifdef FORCE_SHADER_CACHE
    assertm(false, "cached shader missing");
    return nullptr;
#else
    const char* filename = compileOptions.filename;

    if (!glslangInitialized)
    {
        glslang::InitializeProcess();
        glslangInitialized = true;
    }

    // loading
#ifdef WORKAROUND_RENDERDOC_SHADER_EDIT
    std::string unpathedFileName = GetFileName(filename);

    char buf[2048];
    sprintf_s(buf, "#include \"%s\"\n", unpathedFileName.c_str());

    const char* bytes = buf;
    size_t fileSize = strlen(buf);
#else
    size_t fileSize;
    const char* bytes = LoadFile(filename, fileSize);
    assertm(bytes, "LoadFile(%s) produced no bytes", filename);
#endif

    EShLanguage ShaderType = compileOptions.language;

    // glslang setup
    glslang::TShader Shader(ShaderType);
    Shader.setStringsWithLengths(&bytes, (int*)&fileSize, 1); // setStringsWithLengths() would avoid
    Shader.setPreamble(compileOptions.definesString);
#ifdef FORCE_HLSL
    Shader.setEntryPoint(compileOptions.entryPoint);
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
    if (compileFlags & CompileFlag_MergeTextureSamplers)
        Shader.setTextureSamplerTransformMode(EShTexSampTransUpgradeTextureRemoveSampler); // not sure how portable this is to dxc yet, but this simplifies dealing with reflection

    TBuiltInResource* Resources = GetResources();
#ifdef FORCE_HLSL
    EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules | EShMsgReadHlsl | EShMsgHlslLegalization);
#else
    EShMessages messages = (EShMessages)(EShMsgSpvRules | EShMsgVulkanRules);
#endif
    messages = (EShMessages) (messages | EShMsgDebugInfo); // we don't get any source without this. if we strip the header and spirv-dis the cache files we can prove this

    const int DefaultVersion = 100;

    // preprocess
    DirStackFileIncluder Includer;

    std::string Path = GetFilePath(filename);
    Includer.pushExternalLocalDirectory(Path);

    // 
#if !defined WORKAROUND_PREPROCESS_USING_SEPARATE_SHADER
    if (!Shader.preprocess(Resources, DefaultVersion, ENoProfile, false, false, messages, &PreprocessedGLSL, Includer))//test:change to ECoreProfile
    {
        Log("GLSL Preprocessing Failed for: %s\n", filename);
        Log("%s\n", Shader.getInfoLog());
        Log("%s\n", Shader.getInfoDebugLog());
        assert(false);

        // TODO: somehow return invalid
    }

    const char* PreprocessedCStr = PreprocessedGLSL.c_str();
    Shader.setStrings(&PreprocessedCStr, 1);
#else
    std::string PreprocessedGLSL;
    const char* PreprocessedCStr = "";
    {
        glslang::TShader DummyShader(ShaderType);
        DummyShader.setStringsWithLengths(&bytes, (int*)&fileSize, 1); // setStringsWithLengths() would avoid
        DummyShader.setPreamble(compileOptions.definesString);
        #ifdef FORCE_HLSL
        DummyShader.setEntryPoint(compileOptions.entryPoint);
        #endif

        if (!DummyShader.preprocess(Resources, DefaultVersion, ENoProfile, false, false, messages, &PreprocessedGLSL, Includer))//test:change to ECoreProfile
        {
            Log("GLSL Preprocessing Failed for: %s\n", filename);
            Log("%s\n", DummyShader.getInfoLog());
            Log("%s\n", DummyShader.getInfoDebugLog());
            assert(false);

            // TODO: somehow return invalid
        }

        PreprocessedCStr = PreprocessedGLSL.c_str();
    }
#endif

#ifdef USE_SHADER_CACHE
    {
        THasher crc;
        crc.Add(PreprocessedCStr);
        crc.Add(compileOptionsCRC); // we definitely need this when optimisation flag changes, as this is read later, lets dump the whole lot in
        if (compileFlags)
            crc.Add(compileFlags);

        THashType preprocHash = crc.Get();
        if (preprocHash == cachedPreprocHash)
        {
            return cachedShader;
        }
        else
        {
            // hash has changed, we need to rebuild shader
            cachedPreprocHash = preprocHash;
        }
    }
#endif

    Log("CompileGLSL Compile(%s)\n", compileOptions.filename);

    // Compilation
#ifdef WORKAROUND_PREPROCESS_USING_SEPARATE_SHADER
    if (!Shader.parse(Resources, DefaultVersion, false, messages, Includer))
#else
    if (!Shader.parse(Resources, DefaultVersion, false, messages))
#endif
    {
        Log("GLSL Parsing Failed for: %s\n", filename);
        Log("%s\n", Shader.getInfoLog());
        Log("%s\n", Shader.getInfoDebugLog());

        //OutputDebugStringA(PreprocessedCStr);//Log("%s\n", PreprocessedCStr);

        assert(false);
#ifdef USE_SHADER_CACHE
        delete[] cachedShader;
#endif
        return nullptr;
    }

    glslang::TProgram Program;
    Program.addShader(&Shader);

    if (!Program.link(messages))
    {
        Log("GLSL Linking Failed for: %s\n", filename);
        Log("%s\n", Shader.getInfoLog());
        Log("%s\n", Shader.getInfoDebugLog());
        LogHLSL(PreprocessedCStr);

        assert(false);
#ifdef USE_SHADER_CACHE
        delete[] cachedShader;
#endif
        return nullptr;
    }

    // SpirV convert to stl buffer
    std::vector<unsigned int> SpirV;
    spv::SpvBuildLogger logger;
    glslang::SpvOptions spvOptions;
#ifdef DEBUG_DISABLE_OPTIMISE
#else
    spvOptions.disableOptimizer = !compileOptions.optimise;
#endif
    spvOptions.generateDebugInfo = true;
    spvOptions.validate = true;

#if 0
    if (compileOptions.debug) // requires VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME in LogicalDevice.cpp
    {
        spvOptions.emitNonSemanticShaderDebugInfo = true;
        spvOptions.emitNonSemanticShaderDebugSource = true;
    }
#endif

#if 0 // 1.1.130.0 with stock spirv-tools fails, build your own
    // TODO: what's going on here
    // seems to be https://github.com/KhronosGroup/SPIRV-Tools/issues/1402 but my code is newer than that
    // it was https://github.com/KhronosGroup/SPIRV-Tools/issues/3118
    if (strstr(filename, "DeferredLightingPixel.hlsl") || strstr(filename, "SSAOPixel.hlsl") || strstr(filename, "GodRaysPixel.hlsl"))
        spvOptions.disableOptimizer = true;
#endif

    glslang::GlslangToSpv(*Program.getIntermediate(ShaderType), SpirV, &logger, &spvOptions);

    std::string conversionMessages = logger.getAllMessages();
    if (conversionMessages.length())
    {
        bool warn = true;

        /*
         * #NonSemanticShaderDebugDodgySpirv (remember to turn off USE_SHADER_CACHE while testing)
         * 
         * when non-semantic debug info enabled (renderdoc can make use of this for stepping) [and we build with ENABLE_OPT?],
         * it inserts the OpExtInst and OpLabel before the OpVariable which voilates the rule
         * "All OpVariable instructions in a function must be the first instructions in the first block.".
         * 
         * % main = OpFunction % void None % 14
         * % 5379 = OpExtInst % void% 11 DebugNoLine
         * % 16 = OpLabel
         * OpLine % 8 84 1
         * % 3109 = OpVariable % _ptr_Function__arr_mat4v4float_uint_4 Function  # problem is here
         * % 2574 = OpVariable % _ptr_Function__arr_float_uint_4 Function
         * % 5380 = OpExtInst % void% 11 DebugScope % 136 % 2568
         * 
         * the generated code seems fine, so ignore this
         */
        if (spvOptions.emitNonSemanticShaderDebugInfo)
        {
            if (VulkanDebug::WhitelistContains(conversionMessages.c_str()))
                warn = false;
        }

        if (warn)
        {
            Log("%s\n", conversionMessages.c_str());

            LogHLSL(PreprocessedCStr);

            LogDisassembly(SpirV);

            assertm(false, "%s: compile failed", filename);
        }
    }

    // copy out to c buffer
    size = SpirV.size() * sizeof(unsigned int);
    char* buffer = new char[size];

    if (buffer)
        memcpy(buffer, SpirV.data(), size);

#ifdef USE_SHADER_CACHE
    ShaderCache::Save(compileOptionsCRC, cachedPreprocHash, buffer, size);

    delete[] cachedShader;
#endif
    return buffer;
#endif
}