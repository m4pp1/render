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
    DX11Material(Device* device, MaterialSetup& setup)
        : Material(setup)
        , m_vertexConstantBuffer(nullptr)
        , m_pixelConstantBuffer(nullptr)
    {
        // textures first: the TextureLoaded() callback may update the uniform buffers
        for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
        {
            const MaterialTextureSetup& texSetup = *iter;
            
            MaterialSlotData slotData;
            slotData.Init(texSetup); // TODO: nothing in Material::SetMaterialSlotData() is handled

            setup.TextureLoaded(texSetup, slotData.m_texture); // MAT_TODO: this is weird. /possibly/ we should expose the textures to the Material and callback there.

            m_materialSlotData.push_back(slotData);
        }

        if (setup.m_numVertUniformBytes)
        {
            std::string vbName(setup.m_name);
            vbName.append("VB");
            m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName(vbName), setup.m_vertUniformBytes, (UINT)setup.m_numVertUniformBytes, true);
        }

        if (setup.m_numFragUniformBytes)
        {
            std::string pbName(setup.m_name);
            pbName.append("PB");
            m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName(pbName), setup.m_fragUniformBytes, (UINT)setup.m_numFragUniformBytes, true);
        }

        // TODO: ?!
        //m_pixelConstantBufferCache.m_matSpecularColourShininess = DirectX::XMFLOAT4(0, 0, 0, Device::s_specPowerRangeMin);
    }

    ~DX11Material()
    {
        for (std::vector<MaterialSlotData>::iterator iter = m_materialSlotData.begin(); iter != m_materialSlotData.end(); ++iter)
        {
            iter->Free();
        }

        delete m_vertexConstantBuffer;
        delete m_pixelConstantBuffer;
    }

    void Set(Device* device)
    {
        if (m_vertexConstantBuffer)
            device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PerObjectMaterial, m_vertexConstantBuffer);
        
        if (m_pixelConstantBuffer)
            device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PerObjectMaterial, m_pixelConstantBuffer);

        for (std::vector<MaterialSlotData>::iterator iter = m_materialSlotData.begin(); iter != m_materialSlotData.end(); ++iter)
        {
            const MaterialSlotData& slotData = *iter;

            device->SetPixelShaderResource(slotData.m_materialSlotID, slotData.m_texture, slotData.m_sampler);
        }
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

    std::vector<MaterialSlotData> m_materialSlotData;

    // TODO: some way of updating this
    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_pixelConstantBuffer;
};

inline void DX11Material::MaterialSlotData::Init(const MaterialTextureSetup& setup)
{
    assert(m_texture == NULL); // no support for reassigning slots. could add Free() if necessary
    int result;
    m_texture = TextureManager::Load(setup, &result);
    m_sampler = Device::Get()->CreateTextureSampler(setup.m_sampler);
    m_materialSlotID = setup.m_materialSlotID;
    m_uvChannel = setup.m_uvSource;
    m_isX2Bias = (result & Device::LoadResult_IsX2Bias);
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
