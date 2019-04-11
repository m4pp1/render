#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/GLSLang/GLSLangCompiler.h"
#include "RenderAPI/Vulkan/Vulkan.h"

#define DYNAMIC_COMPILATION
//#define DEBUG_WRITE_SPIRV

VulkanShaderCode* VulkanShaderCode::Create(
    VkDevice vkLogicalDevice,
    const ShaderCodeSetup& shaderCodeSetup,
    const ShaderDefineVector& engineDefines)
{
    const char* filename = shaderCodeSetup.m_file.c_str();
    EShLanguage language;
    switch (shaderCodeSetup.m_type)
    {
    case ShaderType_Vert:
        /*#ifdef DYNAMIC_COMPILATION
        filename = "shaders/SimpleVertex.hlsl";
        #else
        filename = "shaders/vulkan-vert.spv";
        #endif*/
        language = EShLangVertex;
        break;
    case ShaderType_Frag:
        /*#ifdef DYNAMIC_COMPILATION
        filename = "shaders/SimplePixel.hlsl";
        #else
        filename = "shaders/vulkan-frag.spv";
        #endif*/
        language = EShLangFragment;
        break;
    default:
        assertm(false, "invalid shader type");
        return nullptr;
    }

#ifdef DYNAMIC_COMPILATION
    ShaderDefineVector allDefines(shaderCodeSetup.GetDefines());
    allDefines.push_back(ShaderDefine("YAY_VULKAN", "1"));
    for (ShaderDefineVector::const_iterator iter = engineDefines.begin(); iter != engineDefines.end(); ++iter)
        allDefines.push_back(*iter);

    const char* definesString = ShaderDefineVectorToString(allDefines);

    const std::vector<unsigned int> bufferInts = CompileGLSL(filename, language, definesString);
    char* buffer = (char*)bufferInts.data();
    size_t size = bufferInts.size() * sizeof(unsigned int);
#else
    size_t size;
    char* buffer = LoadFile(filename, size);
    assert(buffer);
#endif

#ifdef DEBUG_WRITE_SPIRV
    FILE* fout;
    if (!fopen_s(&fout, "plap.bin", "wb"))
    {
        fwrite(buffer, size, 1, fout);
        fclose(fout);
    }
#endif

    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = size;
    createInfo.pCode = reinterpret_cast<const uint32_t*>(buffer);

    VkShaderModule shaderModule;
    VkResult result = vkCreateShaderModule(vkLogicalDevice, &createInfo, nullptr, &shaderModule);
    assert(result == VK_SUCCESS);

    SpvReflectShaderModule reflection;
    SpvReflectResult reflectionResult = spvReflectCreateShaderModule(size, buffer, &reflection);
    assert(reflectionResult == SPV_REFLECT_RESULT_SUCCESS);

    return new VulkanShaderCode(shaderModule, reflection);
}

VulkanShaderCode::VulkanShaderCode(VkShaderModule vkShaderModule, const SpvReflectShaderModule& reflection)
    : m_vkShaderModule(vkShaderModule)
    , m_reflection(reflection)
{
}

VulkanShaderCode::~VulkanShaderCode()
{
    vkDestroyShaderModule(gVulkan.GetVkDevice(), m_vkShaderModule, nullptr);
    spvReflectDestroyShaderModule(&m_reflection);
}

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

const char* VulkanShaderCode::ShaderDefineVectorToString(const ShaderDefineVector& shaderDefinesVector)
{
    size_t numBytes = 0;
    for (ShaderDefineVector::const_iterator iter = shaderDefinesVector.begin(); iter != shaderDefinesVector.end(); ++iter)
        numBytes += DefineToLine(*iter).length();
    numBytes++;

    char* bytes = new char[numBytes], *c = bytes;
    memset(bytes, 0x42, numBytes);
    for (ShaderDefineVector::const_iterator iter = shaderDefinesVector.begin(); iter != shaderDefinesVector.end(); ++iter)
    {
        std::string line = DefineToLine(*iter).c_str();
        size_t lineBytes = line.length();

        memcpy(c, line.c_str(), lineBytes);
        c += lineBytes;
    }

    *c = 0;
    return bytes;
}

void VulkanShaderCode::GatherBindings(std::vector<SpvReflectDescriptorBinding*>& bindings) const
{
    SpvReflectResult result;
    uint32_t numBindings;

    result = spvReflectEnumerateDescriptorBindings(&m_reflection, &numBindings, nullptr);
    assert(result == SPV_REFLECT_RESULT_SUCCESS);

    bindings.resize(numBindings);
    if (numBindings)
        result = spvReflectEnumerateDescriptorBindings(&m_reflection, &numBindings, &bindings[0]);
}
