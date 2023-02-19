#include "stdafx.h"
#include "RenderAPI/Vulkan/Derived/VulkanShaderCode.h"
#include "RenderAPI/Vulkan/glslang/GLSLangCompiler.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "System/Log.h"

//#define DEBUG_DUMP_BINDINGS
//#define DEBUG_DUMP_INPUT_OUTPUT

VulkanShaderCode* VulkanShaderCode::Create(
    const LogicalDevice& logicalDevice,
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
    compileOptions.debug = ( (logicalDevice.GetEnabledExtensions() & LogicalDevice::EnabledExtensions_ShaderNonSemanticInfo) != 0);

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

#ifdef DEBUG_DUMP_BINDINGS // useful when you hit unaligned offset errors
    Log("dumping bindings for %s (%s) (%s)\n", compileOptions.filename, optimise ? "optimsed" : "unopt", compileOptions.definesString);
    for (const VulkanShaderCode::Binding& binding : shaderCode->GetCachedBindings())
    {
        Log("%d:%2d type:%20s name:%s\n", binding.m_set, binding.m_binding, binding.m_typeName, binding.m_name);

        std::vector<VulkanShaderCode::Member> members;
        GatherMembers(binding, members);
        for(const VulkanShaderCode::Member& member : members)
            Log("%32s type:%20s name:%s (offset:%d size:%d)\n", "", member.m_typeName.c_str(), member.m_name.c_str(), member.m_absolute_offset, member.m_size);
    }
#endif

    VkShaderModuleCreateInfo createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = size;
    createInfo.pCode = reinterpret_cast<const uint32_t*>(buffer);

    VkResult result = vkCreateShaderModule(logicalDevice.GetDevice(), &createInfo, nullptr, &shaderCode->m_vkShaderModule);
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

    SpvReflectResult result;

    // gather bindings
    {
        std::vector<SpvReflectDescriptorBinding*> spvBindings;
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

#ifdef DEBUG_DUMP_INPUT_OUTPUT // don't have any legit reasons to store this, so far - just for debugging
    // gather inputs
    std::vector<SpvReflectInterfaceVariable*> spvInputs;
    uint32_t numInputs;
    result = spvReflectEnumerateInputVariables(&m_reflection, &numInputs, nullptr);
    assert(result == SPV_REFLECT_RESULT_SUCCESS);
    spvInputs.resize(numInputs);
    if (numInputs)
        result = spvReflectEnumerateInputVariables(&m_reflection, &numInputs, &spvInputs[0]);

    // gather outputs
    std::vector<SpvReflectInterfaceVariable*> spvOutputs;
    uint32_t numOutputs;
    result = spvReflectEnumerateOutputVariables(&m_reflection, &numOutputs, nullptr);
    assert(result == SPV_REFLECT_RESULT_SUCCESS);
    spvOutputs.resize(numOutputs);
    if (numOutputs)
        result = spvReflectEnumerateOutputVariables(&m_reflection, &numOutputs, &spvOutputs[0]);

    for (uint32_t i = 0; i < numInputs; ++i)
        Log("IN  %2d:%s\n", spvInputs[i]->location, spvInputs[i]->name);
    for (uint32_t i = 0; i < numOutputs; ++i)
        Log("OUT %2d:%s\n", spvOutputs[i]->location, spvOutputs[i]->name);
#endif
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

void VulkanShaderCode::GatherMembers(const Binding& binding, std::vector<Member>& members)
{
    GatherMembersRecurse(*binding.m_block, "", members);
}

void VulkanShaderCode::GatherMembersRecurse(const SpvReflectBlockVariable& block, const std::string& baseName, std::vector<Member> members)
{
    const SpvReflectBlockVariable* membersBegin = block.members;
    const SpvReflectBlockVariable* membersEnd = block.members + block.member_count;

    for (const SpvReflectBlockVariable* memberIn = membersBegin; memberIn < membersEnd; ++memberIn)
    {
        SpvReflectTypeDescription* typeDescription = memberIn->type_description;

        std::string fullName;
        if (baseName.size())
            fullName = baseName + ".";
        fullName.append(std::string(typeDescription->struct_member_name));

        Member memberOut;
        memberOut.m_name = fullName;

        const char* typeName = typeDescription->type_name ? typeDescription->type_name : "unknown";
        switch (typeDescription->op)
        {
        case SpvOpTypeInt:      typeName = "int"; break;
        case SpvOpTypeFloat:    typeName = "float"; break;
        case SpvOpTypeVector:   typeName = "vector"; break;
        case SpvOpTypeMatrix:   typeName = "matrix"; break;
        default:                break;
        }
        memberOut.m_typeName = typeName;
        const SpvReflectNumericTraits& numericTraits = typeDescription->traits.numeric;
        if (numericTraits.vector.component_count)
            memberOut.m_typeName.append(std::to_string(numericTraits.vector.component_count));
        const SpvReflectArrayTraits& arrayTraits = typeDescription->traits.array;
        for (uint32_t i = 0; i < arrayTraits.dims_count; ++i)
        {
            memberOut.m_typeName.append("[");
            memberOut.m_typeName.append(std::to_string(arrayTraits.dims[i]));
            memberOut.m_typeName.append("]");
        }

        memberOut.m_absolute_offset = memberIn->absolute_offset;
        memberOut.m_size = memberIn->size;

        members.push_back(memberOut);

        GatherMembersRecurse(*memberIn, fullName, members);
    }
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