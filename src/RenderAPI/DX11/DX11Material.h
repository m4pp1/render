#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DX11/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Texture/DX11TextureSampler.h"
#include "RenderAPI/Core/Manager/TextureManager.h"

class DX11Material : public Material
{
public:
    DX11Material(Device* device, MaterialSetup& materialSetup)
        : Material(materialSetup)
    {
        memset(m_constantBuffer, 0, sizeof(m_constantBuffer));

        // textures first: the TextureLoaded() callback may update the uniform buffers
        std::vector<ResolvedTexture> resolvedTextures[num_ShaderType];
        for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            LoadTextureArray((ShaderType)shaderType, materialSetup, materialSetup.m_textures[shaderType], resolvedTextures[shaderType]);
        SetTextures(materialSetup, resolvedTextures);

        // now the constant buffers
        for (std::vector<ConstantBufferSetup>::const_iterator iter = materialSetup.m_constantBufferSetup.begin(); iter != materialSetup.m_constantBufferSetup.end(); ++iter)
        {
            const ConstantBufferSetup& cbSetup = *iter;

            std::string resName(materialSetup.m_name);

            switch (cbSetup.m_shaderType)
            {
            case ShaderType_Vert:
                resName.append("VCB");
                break;
            case ShaderType_Frag:
                resName.append("PCB");
                break;
            default:
                assert(false);
            }

            assert(cbSetup.m_bufferID < MaxConstantBufferID);
            ConstantBufferSlotData& cbSlot = m_constantBuffer[cbSetup.m_shaderType][cbSetup.m_bufferID];

            cbSlot.m_num = cbSetup.m_num;

            cbSlot.m_buffer = new unsigned char[cbSetup.m_num];
            memcpy(cbSlot.m_buffer, cbSetup.m_bytes, cbSetup.m_num);

            cbSlot.m_constantBuffer = device->CreateConstantBuffer(ResourceName(resName), cbSetup.m_bytes, (UINT)cbSetup.m_num, true);
        }

        // TODO: ?!
        //m_pixelConstantBufferCache.m_matSpecularColourShininess = DirectX::XMFLOAT4(0, 0, 0, Device::s_specPowerRangeMin);
    }

    ~DX11Material()
    {
        for(int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            for (MaterialSlotData& slotData : m_materialSlotData[shaderType])
                slotData.Free();
    }

    // returns our local buffer
    void* Map(Device* device, ShaderType shaderType, const size_t id)
    {
        assert(id < MaxConstantBufferID);
        assert(shaderType < num_ShaderType);

        ConstantBufferSlotData& slot = m_constantBuffer[shaderType][id];
        assert(slot.m_constantBuffer);
        
        return slot.m_buffer;
    }

    // copies our local buffer up to the constant buffer
    void Unmap(Device* device, ShaderType shaderType, const size_t id)
    {
        assert(id < MaxConstantBufferID);
        assert(shaderType < num_ShaderType);

        ConstantBufferSlotData& slot = m_constantBuffer[shaderType][id];
        assert(slot.m_constantBuffer);

        void* pBytes = device->Map(slot.m_constantBuffer);
        memcpy(pBytes, slot.m_buffer, slot.m_num);
        device->Unmap(slot.m_constantBuffer);
    }

    void Set(Device* device)
    {
        for (unsigned int cb = 0; cb < MaxConstantBufferID; ++cb)
        {
            if (m_constantBuffer[ShaderType_Vert][cb].m_constantBuffer)
                device->SetVertexConstantBuffer(cb, m_constantBuffer[ShaderType_Vert][cb].m_constantBuffer);

            if (m_constantBuffer[ShaderType_Frag][cb].m_constantBuffer)
                device->SetPixelConstantBuffer(cb, m_constantBuffer[ShaderType_Frag][cb].m_constantBuffer);
        }

        for (MaterialSlotData& slotData : m_materialSlotData[ShaderType_Vert])
            device->SetVertexShaderResource(slotData.m_materialSlotID, slotData.m_texture, slotData.m_sampler);

        for (MaterialSlotData& slotData : m_materialSlotData[ShaderType_Frag])
            device->SetPixelShaderResource(slotData.m_materialSlotID, slotData.m_texture, slotData.m_sampler);
    }

    void LoadTextureArray(const ShaderType shaderType, MaterialSetup& materialSetup, const std::vector<MaterialTextureSetup>& textureSetupVec, std::vector<ResolvedTexture>& resolvedTextures)
    {
        unsigned int requiredSlots = materialSetup.GetRequiredSlots(shaderType);

        if (requiredSlots > 0)
        {
            resolvedTextures.resize(requiredSlots);
            memset(resolvedTextures.data(), 0, resolvedTextures.size() * sizeof(resolvedTextures[0]));

            for (const MaterialTextureSetup& texSetup : textureSetupVec)
                LoadTexture(shaderType, materialSetup, texSetup, resolvedTextures);
        }
    }

    void LoadTexture(const ShaderType shaderType, MaterialSetup& materialSetup, const MaterialTextureSetup& textureSetup, std::vector<ResolvedTexture>& resolvedTextures)
    {
        MaterialSlotData slotData;
        slotData.Init(textureSetup);
        m_materialSlotData[shaderType].push_back(slotData);

        materialSetup.TextureLoaded(textureSetup, slotData.m_texture);

        ResolvedTexture resolved;
        resolved.m_textureSetup = &textureSetup;
        resolved.m_texture = slotData.m_texture;
        resolvedTextures[textureSetup.m_materialSlotID] = resolved;
    }

    class MaterialSlotData
    {
    public:
        MaterialSlotData() : m_texture(NULL) {}
        ~MaterialSlotData() { /*Free(); << removed as we copy ctor this */ }

        void Init(const MaterialTextureSetup& setup);
        void Free();

        const MaterialSlotData* Get() const { return (m_texture != NULL) ? this : NULL; }

        Texture* m_texture;
        TextureSampler* m_sampler;
        unsigned int m_materialSlotID;
        unsigned int m_uvChannel;
        bool m_isX2Bias;
    };

    std::vector<MaterialSlotData> m_materialSlotData[num_ShaderType];

    struct ConstantBufferSlotData
    {
        ~ConstantBufferSlotData()
        {
            delete[] m_buffer;
        }

        ConstantBuffer* m_constantBuffer;
        void*           m_buffer;
        size_t          m_num;
    };

    static const int MaxConstantBufferID = 6;
    ConstantBufferSlotData m_constantBuffer[num_ShaderType][MaxConstantBufferID];
};

inline void DX11Material::MaterialSlotData::Init(const MaterialTextureSetup& setup)
{
    assert(m_texture == NULL); // no support for reassigning slots. could add Free() if necessary
    int result;
    if (setup.m_existingTexture)
    {
        m_texture = setup.m_existingTexture;
        result = 0; // TODO: somehow copy m_isX2Bias from orginal material
    }
    else
        m_texture = TextureManager::Load(setup, &result);
    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler, m_texture->GetMipLevels());
    m_materialSlotID = setup.m_materialSlotID;
    m_uvChannel = setup.m_uvSource;
    m_isX2Bias = (result & Device::LoadResult_IsX2Bias); // legacy?
}

inline void DX11Material::MaterialSlotData::Free()
{
    if (m_texture)
    {
        TextureManager::Free(m_texture);
        assert(m_sampler);
        delete m_sampler;

        m_texture = NULL;
    }
}
