#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DX11/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Texture/DX11TextureSampler.h"
#include "Renderer/Texture/TextureManager.h" // DEP_TODO: 

class DX11Material : public Material
{
public:
    DX11Material(Device* device, const MaterialSetup& setup)
        : Material(setup)
        , m_vertexConstantBuffer(nullptr)
        , m_pixelConstantBuffer(nullptr)
    {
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

        for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
        {
            const MaterialTextureSetup& setup = *iter;
            
            MaterialSlotData slotData;
            slotData.Init(setup); // TODO: nothing in Material::SetMaterialSlotData() is handled

            m_materialSlotData.push_back(slotData);
        }

        // TODO: cull mode and blending from Material (though not here, needs to be PipelineState :P)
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
