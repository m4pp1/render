#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/glslang/GLSLangCompiler.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

VulkanShaderCode* VulkanShaderCode::Create(
    VkDevice vkLogicalDevice,
    const ShaderCodeSetup& shaderCodeSetup,
    const ShaderDefineVector& engineDefines,
    bool optimise)
{
    CompileOptions compileOptions;

    compileOptions.filename = shaderCodeSetup.m_filename.c_str();
    switch (shaderCodeSetup.m_type)
    {
    case ShaderType_Vert:
        compileOptions.language = EShLangVertex;
        break;
    case ShaderType_Frag:
        compileOptions.language = EShLangFragment;
        break;
    default:
        assertm(false, "invalid shader type");
        return nullptr;
    }

    ShaderDefineVector allDefines(shaderCodeSetup.m_defines);
    allDefines.push_back(ShaderDefine("YAY_VULKAN", "1"));
    for (ShaderDefineVector::const_iterator iter = engineDefines.begin(); iter != engineDefines.end(); ++iter)
        allDefines.push_back(*iter);

    compileOptions.definesString = ShaderDefineVectorToString(allDefines);
    compileOptions.entryPoint = shaderCodeSetup.m_entryPoint;
    compileOptions.optimise = optimise;

    size_t size;
    const char* buffer = CompileGLSL(compileOptions, size);
    assert(buffer);

#ifdef VK_REFLECTION
    SpvReflectShaderModule reflection;
    SpvReflectResult reflectionResult = spvReflectCreateShaderModule(size, buffer, &reflection);
    assert(reflectionResult == SPV_REFLECT_RESULT_SUCCESS);
#endif

    VulkanShaderCode* shaderCode = new VulkanShaderCode(
        shaderCodeSetup
#ifdef VK_REFLECTION
        , reflection
#endif
    );

    Log("dumping bindings\n");
    for (const VulkanShaderCode::Binding& binding : shaderCode->GetCachedBindings())
    {
        Log("%d:%2d type:%20s name:%s\n", binding.m_set, binding.m_binding, binding.m_typeName, binding.m_name);

        std::vector<VulkanShaderCode::Binding::Member> members;
        for(const VulkanShaderCode::Binding::Member& member : members)
            Log("%32s type:%20s name:%s (offset:%d size:%d)\n", "", member.m_typeName.c_str(), member.m_name.c_str(), member.m_absolute_offset, member.m_size);
    }

    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = size;
    createInfo.pCode = reinterpret_cast<const uint32_t*>(buffer);

    VkResult result = vkCreateShaderModule(vkLogicalDevice, &createInfo, nullptr, &shaderCode->m_vkShaderModule);
    assert(result == VK_SUCCESS);

    delete[] compileOptions.definesString;
    delete[] buffer;

    return shaderCode;
}

VulkanShaderCode::VulkanShaderCode(
    const ShaderCodeSetup& shaderCodeSetup
#ifdef VK_REFLECTION
    , const SpvReflectShaderModule& reflection
#endif
)
    : ShaderCode(shaderCodeSetup)
    , m_vkShaderModule(nullptr)
#ifdef VK_REFLECTION
    , m_reflection(reflection)
#endif
{
#ifdef VK_REFLECTION
    ValidateEntryPoint();
#endif

    // gather bindings
    std::vector<SpvReflectDescriptorBinding*> spvBindings;
    SpvReflectResult result;
    uint32_t numBindings;

    result = spvReflectEnumerateDescriptorBindings(&m_reflection, &numBindings, nullptr);
    assert(result == SPV_REFLECT_RESULT_SUCCESS);

    spvBindings.resize(numBindings);
    if (numBindings)
        result = spvReflectEnumerateDescriptorBindings(&m_reflection, &numBindings, &spvBindings[0]);

    for (SpvReflectDescriptorBinding* spvBinding : spvBindings)
    {
        Binding binding(spvBinding);
        m_bindings.push_back(binding);
    }
}

VulkanShaderCode::~VulkanShaderCode()
{
    vkDestroyShaderModule(gVulkan.GetVkDevice(), m_vkShaderModule, nullptr);
#ifdef VK_REFLECTION
    spvReflectDestroyShaderModule(&m_reflection);
#endif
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

#ifdef VK_REFLECTION
void VulkanShaderCode::GatherInputAttributes(std::vector<SpvReflectInterfaceVariable*>& inputAttributes) const
{
    SpvReflectResult result;
    uint32_t numInputs;

    result = spvReflectEnumerateInputVariables(&m_reflection, &numInputs, nullptr);
    assert(result == SPV_REFLECT_RESULT_SUCCESS);

    inputAttributes.resize(numInputs);
    if (numInputs)
        result = spvReflectEnumerateInputVariables(&m_reflection, &numInputs, &inputAttributes[0]);
}

void VulkanShaderCode::ValidateEntryPoint() const
{
    for (uint32_t i = 0; i < m_reflection.entry_point_count; ++i)
    {
        const SpvReflectEntryPoint& entryPoint = m_reflection.entry_points[i];

        if (!strcmp(entryPoint.name, m_setup.m_entryPoint))
        {
            switch (m_setup.m_type)
            {
            case ShaderType_Vert:
                assert(entryPoint.shader_stage & SPV_REFLECT_SHADER_STAGE_VERTEX_BIT);
                break;
            case ShaderType_Frag:
                assert(entryPoint.shader_stage & SPV_REFLECT_SHADER_STAGE_FRAGMENT_BIT);
                break;
            default:
                assert(false);
                break;
            }

            return;
        }
    }

    assertm(false, "entry point %s not found in for shaderType %d", m_setup.m_entryPoint, m_setup.m_type);
}


#endif