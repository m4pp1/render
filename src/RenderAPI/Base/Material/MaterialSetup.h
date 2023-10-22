#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/TextureView.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"

class Texture;

// forward declare SceneRenderPass, which we'll define outside RenderAPI/
enum SceneRenderPass : int;
const int DefaultRenderPass = 2; // 'SceneRenderPass_Opaque' (TODO: this is a really weird setup)

// somewhat wastefully, these come from my original dx enumerations so start at 2
// note these may not be the slots which will be used in vulkan, as frag has an offset.
// note: these are cbuffer ids, but are afaik legacy as i use reflection now
enum MaterialUniformSlots
{
    MaterialUniformSlot_Default = 2,
    MaterialUniformSlot_Effect = 4,
};

struct MaterialTextureSetup : TextureSetup
{
    MaterialTextureSetup(const char* name)
        : m_existingTexture(nullptr)
        , m_materialSlotName(name)
        , m_materialSlotID(-1)
        , m_uvChannel(0)
        , m_skipDescriptorWrite(false)
    {
        m_viewData.m_mipIndex = TextureViewData::AllMips;
        m_viewData.m_layerIndex = TextureViewData::AllLayers;
    }

    // copy ctor to cope with lack of shared_ptr<> in MaterialTextureSetup
    MaterialTextureSetup(const MaterialTextureSetup& other);
    ~MaterialTextureSetup();

    Texture*                m_existingTexture;
    TextureViewData         m_viewData;         // TODO: this /could/ go in TextureSetup instead? definitely: we should use TextureViewData
    TextureSamplerSetup     m_sampler;
    const char*             m_materialSlotName;
    unsigned int            m_materialSlotID;   // eg. GenericMaterialSlotID << if trying to set this directly, you will also need to change m_materialSlotName
    unsigned int            m_uvChannel;        // ie. 0=TEXCOORD0 etc (likely this is the binding index in Vulkan)
    bool                    m_skipDescriptorWrite;
};

// bare minimum to setup a Material, we should use this wherever we wish to set Texture(s).
// actual uniform data will be written in later (? - potentially we could pass the buffer in here)
// no state belongs here, only textures and uniform data.
struct MaterialSetup
{
    // friends to avoid exposing private data
    // only real alternative is making it public
    friend class Material;
    friend class DX11Material;
    friend class VulkanMaterial;

    // helper structs
    struct ConstantBufferSetup
    {
        const char*             m_bufferName;
        //uint32_t                m_bufferID;
        ShaderType              m_shaderType;

        void*                   m_bytes;
        size_t                  m_num;
    };

    struct StorageBufferSetup
    {
        const char*             m_bufferName;
        //uint32_t                m_bufferID;         // under DX these will clash with m_materialSlotID as StructuredBuffers are implemented as textures, take care to avoid collisions
        ShaderType              m_shaderType;

        size_t                  m_structSize;
        size_t                  m_numStructs;
    };

    struct CustomSamplerSetup
    {
        CustomSamplerSetup(const char* name, const ShaderType shaderType, const TextureSamplerSetup& setup, const bool skipDescriptorWrite)
            : m_bufferName(name)
            , m_shaderType(shaderType)
            , m_samplerSetup(setup)
            , m_skipDescriptorWrite(skipDescriptorWrite)
        {
        }

        const char*                     m_bufferName;
        ShaderType                      m_shaderType;
        TextureSamplerSetup             m_samplerSetup;     // change to m_sampler, per MaterialTextureSetup?
        bool                            m_skipDescriptorWrite;
    };

    MaterialSetup()
        : m_sceneRenderPass((SceneRenderPass)DefaultRenderPass)
        /*,   m_forceTransparent(false)*/
    {
    }

    std::string                 m_name;
    SceneRenderPass				m_sceneRenderPass;
    /*bool                        m_forceTransparent;*/

    void SetTexture(ShaderType shaderType, const MaterialTextureSetup& textureSetup);
    void FreeTexture(ShaderType shaderType, const unsigned int materialSlotID);

    MaterialTextureSetup* GetTexture(const ShaderType shaderType, const unsigned int materialSlotID)
    {
        assert(shaderType < num_ShaderType);
        std::vector<MaterialTextureSetup>& existingTextureSetups = m_textures[shaderType];

        for (std::vector<MaterialTextureSetup>::iterator iter = existingTextureSetups.begin(); iter != existingTextureSetups.end(); ++iter)
            if (iter->m_materialSlotID == materialSlotID)
                return &(*iter);

        return nullptr;
    }

    const MaterialTextureSetup* GetTexture(const ShaderType shaderType, const char* materialSlotName) const
    {
        assert(shaderType < num_ShaderType);

        for (const MaterialTextureSetup& existingTextureSetup : m_textures[shaderType])
            if (existingTextureSetup.m_materialSlotName == materialSlotName) // NOTE: pointer compare, not string compare
                return &existingTextureSetup;

        return nullptr;
    }

    //MaterialTextureSetup* GetTexture(const ShaderType shaderType, const char* materialSlotName)
    //{
    //    return GetTexture(shaderType, materialSlotName);
    //}

    void AddConstantBuffer(/*uint32_t bufferID*/const char* bufferName, ShaderType shaderType, void* bytes, size_t num)
    {
        ConstantBufferSetup cbSetup;
        cbSetup.m_bufferName = bufferName;//cbSetup.m_bufferID = bufferID;
        cbSetup.m_shaderType = shaderType;
        cbSetup.m_bytes = bytes;
        cbSetup.m_num = num;
        AddConstantBuffer(cbSetup);
    }

    void AddConstantBuffer(const ConstantBufferSetup& cbSetup)
    {
        m_constantBufferSetup.push_back(cbSetup);
    }

    void AddStorageBuffer(const StorageBufferSetup& sbSetup)
    {
        m_storageBufferSetup.push_back(sbSetup);
    }

    void AddCustomSampler(const CustomSamplerSetup& customSamplerSetup)
    {
        m_customSamplerSetup.push_back(customSamplerSetup);
    }

    void AddDefine(const ShaderType shaderType, const ShaderDefine& shaderDefine)
    {
        assert(shaderType < num_ShaderType);
        m_defines[shaderType].push_back(shaderDefine);
    }

    bool IsUVChannelRequired(ShaderType shaderType, const unsigned int uvChannel) const // TODO: can we deprecate the one in Material now?
    {
        assert(shaderType < num_ShaderType);

        for (const MaterialTextureSetup& setup : m_textures[shaderType])
            if (setup.m_uvChannel == uvChannel)
                return true;

        return false;
    }

    int GetRequiredSlots(ShaderType shaderType) const
    {
        unsigned int requiredSlots = 0;

        assert(shaderType < num_ShaderType);

        for (const MaterialTextureSetup& texSetup : m_textures[shaderType])
            requiredSlots = std::max(requiredSlots, texSetup.m_materialSlotID + 1);

        return requiredSlots;
    }

    const ShaderDefineVector& GetDefines(const ShaderType shaderType) const
    {
        assert(shaderType < num_ShaderType);
        return m_defines[shaderType];
    }

    //void LoadTexturesInto(struct MaterialSlots& slotsOut) const;

protected:
    // callback fired by Device when a Texture loads, allows you to update your uniforms (eg. dimensions) prior to their upload
    virtual void TextureLoaded(const MaterialTextureSetup& texSetup) {};

    ShaderDefineVector                  m_defines[num_ShaderType];

private:
    // TODO: this is a bit weird; only m_textures has ShaderType param, all the others have a .m_shaderType member. create struct StageData?
    std::vector<ConstantBufferSetup>    m_constantBufferSetup;
    std::vector<StorageBufferSetup>     m_storageBufferSetup;
    std::vector<MaterialTextureSetup>	m_textures[num_ShaderType];
    std::vector<CustomSamplerSetup>     m_customSamplerSetup; // TODO: these should all be pluralised names
};