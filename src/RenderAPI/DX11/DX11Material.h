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
        // textures first: the TextureLoaded() callback may update the uniform buffers
        for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            LoadTextureArray((ShaderType)shaderType, materialSetup, materialSetup.m_textures[shaderType]);

        // copy defines, now MaterialSetup::TextureLoaded() has had the opportunity to add to them
        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            m_defines[shaderType] = materialSetup.m_defines[shaderType];

        // now the constant buffers
        memset(m_constantBuffer, 0, sizeof(m_constantBuffer));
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
        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            for (TextureSlot& slotData : m_textureSlots[shaderType])
                slotData.Done();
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
        // constant buffers
        for (unsigned int cb = 0; cb < MaxConstantBufferID; ++cb)
        {
            if (m_constantBuffer[ShaderType_Vert][cb].m_constantBuffer)
                device->SetVertexConstantBuffer(cb, m_constantBuffer[ShaderType_Vert][cb].m_constantBuffer);

            if (m_constantBuffer[ShaderType_Frag][cb].m_constantBuffer)
                device->SetPixelConstantBuffer(cb, m_constantBuffer[ShaderType_Frag][cb].m_constantBuffer);
        }

        // shader resources
        static const int MaxSlots = 8;
        ID3D11ShaderResourceView* srv[MaxSlots];
        ID3D11SamplerState*       sampler[MaxSlots];

        for (int t = 0; t < num_ShaderType; ++t)
        {
            const std::vector<TextureSlot>& slots = m_textureSlots[t];

            if (slots.size())
            {
                memset(srv, 0, sizeof(srv));
                memset(sampler, 0, sizeof(sampler));

                assert(slots.size() <= MaxSlots);
                for (int s = 0; s < slots.size(); ++s)
                {
                    if (slots[s].m_texture)
                    {
                        srv[s] =     ((DX11Texture*)slots[s].m_texture)->m_shaderResourceView;
                        sampler[s] = ((DX11TextureSampler*)slots[s].m_sampler)->m_samplerState;
                    }
                }

                device->SetShaderResources((ShaderType)t, srv, sampler, (UINT)slots.size());
            }
        }
    }

    void LoadTextureArray(const ShaderType shaderType, MaterialSetup& materialSetup, const std::vector<MaterialTextureSetup>& textureSetupVec)
    {
        unsigned int requiredSlots = materialSetup.GetRequiredSlots(shaderType);

        if (requiredSlots > 0)
        {
            std::vector<TextureSlot>& textureSlots = m_textureSlots[shaderType];
            textureSlots.resize(requiredSlots);

            for (const MaterialTextureSetup& textureSetup : textureSetupVec)
            {
                TextureSlot& slot = textureSlots[textureSetup.m_materialSlotID];

                slot.Init(textureSetup);

                materialSetup.TextureLoaded(textureSetup, slot.m_texture);
            }
        }
    }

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