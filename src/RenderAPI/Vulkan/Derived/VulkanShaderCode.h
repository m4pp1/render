#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Vulkan/Abstractions/VulkanCommon.h"
#include "contrib/SPIRV-Reflect/spirv_reflect.h"

#define VK_REFLECTION

class VulkanShaderCode : public ShaderCode
{
public:
    static VulkanShaderCode* Create(VkDevice vkLogicalDevice, const ShaderCodeSetup& shaderCodeSetup, const ShaderDefineVector& engineDefines, bool optimise);

    ~VulkanShaderCode();

    VkShaderModule m_vkShaderModule;
    const char* GetEntryPoint() const { return m_setup.m_entryPoint; }

    #ifdef VK_REFLECTION
    struct Binding
    {
        static const char* TypeToString(const SpvReflectDescriptorType type)
        {
            #define HANDLE(x) case SPV_REFLECT_DESCRIPTOR_TYPE_##x: return #x;
            switch (type)
            {
            HANDLE(SAMPLER)
            HANDLE(COMBINED_IMAGE_SAMPLER)
            HANDLE(SAMPLED_IMAGE)
            HANDLE(STORAGE_IMAGE)
            HANDLE(UNIFORM_TEXEL_BUFFER)
            HANDLE(STORAGE_TEXEL_BUFFER)
            HANDLE(UNIFORM_BUFFER)
            HANDLE(STORAGE_BUFFER)
            HANDLE(UNIFORM_BUFFER_DYNAMIC)
            HANDLE(STORAGE_BUFFER_DYNAMIC)
            HANDLE(INPUT_ATTACHMENT)
            default: break;
            }
            #undef HANDLE

            assert(false);
            return "unknown";
        }

        Binding() {}
        Binding(const SpvReflectDescriptorBinding* reflectedBinding)
        {
            // note: workaround some reflection curios to give something a bit easier to deal with
            // - only samplers & sampled images use 'name' (and have a null typename)
            // - cbuffers will use 'type_name' as the cbuffer name with an empty name
            m_type = (VkDescriptorType)reflectedBinding->descriptor_type;
            switch (m_type)
            {
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
            case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
                m_name = reflectedBinding->name;
                break;
            default:
                m_name = reflectedBinding->type_description->type_name;
                break;
            }

            m_typeName = TypeToString(reflectedBinding->descriptor_type);
            m_set = reflectedBinding->set;
            m_binding = reflectedBinding->binding;
            m_block = &reflectedBinding->block;
        }

        const char*         m_name;
        const char*         m_typeName;
        VkDescriptorType    m_type;
        uint32_t            m_set;
        uint32_t            m_binding;
        const SpvReflectBlockVariable* m_block;
    };

    struct Member
    {
        std::string     m_name;
        std::string     m_typeName;
        uint32_t        m_absolute_offset;
        uint32_t        m_size;
    };

    const std::vector<Binding>& GetCachedBindings() const { return m_bindings; }

    void GatherInputAttributes(std::vector<SpvReflectInterfaceVariable*>& inputAttributes) const;
    static void GatherMembers(const Binding& binding, std::vector<Member>& members);

    void ValidateEntryPoint() const;
    #endif

protected:
    VulkanShaderCode(
        const ShaderCodeSetup& shaderCodeSetup
    #ifdef VK_REFLECTION
        , const SpvReflectShaderModule& reflection
    #endif
    );

private:
    static std::string DefineToLine(const ShaderDefine& define)
    {
        return std::string("#define ") + define.name + " " + define.value + "\n";
    }

    static const char* ShaderDefineVectorToString(const ShaderDefineVector& shaderDefinesVector);

    #ifdef VK_REFLECTION
    static void GatherMembersRecurse(const SpvReflectBlockVariable& block, const std::string& baseName, std::vector<Member> members);

    SpvReflectShaderModule m_reflection;
    std::vector<Binding> m_bindings;
    #endif
};
