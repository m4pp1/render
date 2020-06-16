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

        }

        struct Member
        {
            std::string     m_name;
            std::string     m_typeName;
            uint32_t        m_absolute_offset;
            uint32_t        m_size;
        };

        void GatherMembers(const SpvReflectDescriptorBinding* reflectedBinding, std::vector<Member&> members)
        {
            AddChildMembers(reflectedBinding->block, "", members);
        }

        void AddChildMembers(const SpvReflectBlockVariable& block, const std::string& baseName, std::vector<Member&> members)
        {
            const SpvReflectBlockVariable* membersBegin = block.members;
            const SpvReflectBlockVariable* membersEnd = block.members + block.member_count;

            for(const SpvReflectBlockVariable* memberIn = membersBegin; memberIn < membersEnd; ++memberIn)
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

                AddChildMembers(*memberIn, fullName, members);
            }
        }

        const char*         m_name;
        const char*         m_typeName;
        VkDescriptorType    m_type;
        uint32_t            m_set;
        uint32_t            m_binding;
    };

    const std::vector<Binding>& GetCachedBindings() const { return m_bindings; }

    void GatherInputAttributes(std::vector<SpvReflectInterfaceVariable*>& inputAttributes) const;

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
    SpvReflectShaderModule m_reflection;
    std::vector<Binding> m_bindings;
    #endif
};
