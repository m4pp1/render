#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DX11/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Texture/DX11TextureSampler.h"
#include "RenderAPI/DX11/Buffer/DX11StructuredBuffer.h"
#include "RenderAPI/Core/Manager/TextureManager.h"

class DX11Material : public Material
{
public:
    DX11Material(Device* device, const MaterialSetup& materialSetup, const MaterialSlots& materialSlots)
        : Material(materialSetup, materialSlots)
    {
        // textures loaded by caller, then copied by base ctor already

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

        // now the constant buffers
        memset(m_structuredBuffer, 0, sizeof(m_structuredBuffer));
        for (std::vector<StorageBufferSetup>::const_iterator iter = materialSetup.m_storageBufferSetup.begin(); iter != materialSetup.m_storageBufferSetup.end(); ++iter)
        {
            const StorageBufferSetup& sbSetup = *iter;

            std::string resName(materialSetup.m_name);

            switch (sbSetup.m_shaderType)
            {
            case ShaderType_Vert:
                resName.append("VSB");
                break;
            case ShaderType_Frag:
                resName.append("PSB");
                break;
            default:
                assert(false);
            }

            assert(sbSetup.m_bufferID < MaxStorageBufferID);
            StructuredBufferSlotData& sbSlot = m_structuredBuffer[sbSetup.m_shaderType][sbSetup.m_bufferID];

            sbSlot.m_num = sbSetup.m_structSize * sbSetup.m_numStructs;
            sbSlot.m_buffer = new unsigned char[sbSlot.m_num];

            sbSlot.m_structuredBuffer = device->CreateStructuredBuffer(ResourceName(resName), nullptr, (Device::GlobalBufferType)-1, (UINT)sbSetup.m_structSize, (UINT)sbSetup.m_numStructs, true);
        }

        // TODO: ?!
        //m_pixelConstantBufferCache.m_matSpecularColourShininess = DirectX::XMFLOAT4(0, 0, 0, Device::s_specPowerRangeMin);
    }

    ~DX11Material()
    {
        // TODO: surely delete the structured buffers and constant buffers?!

        for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
            for (MaterialSlot& slotData : m_materialSlots.m_slots[shaderType])
                slotData.Done();
    }

    // returns our local buffer
    void* MapUniformBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        assert(id < MaxConstantBufferID);
        assert(shaderType < num_ShaderType);

        ConstantBufferSlotData& slot = m_constantBuffer[shaderType][id];
        assert(slot.m_constantBuffer);

        return slot.m_buffer;
    }

    // copies our local buffer up to the constant buffer
    void UnmapUniformBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        assert(id < MaxConstantBufferID);
        assert(shaderType < num_ShaderType);

        ConstantBufferSlotData& slot = m_constantBuffer[shaderType][id];
        assert(slot.m_constantBuffer);

        void* pBytes = device->Map(slot.m_constantBuffer);
        memcpy(pBytes, slot.m_buffer, slot.m_num);
        device->Unmap(slot.m_constantBuffer);
    }

    void* MapStructuredBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        assert(id < MaxStorageBufferID);
        assert(shaderType < num_ShaderType);

        StructuredBufferSlotData& slot = m_structuredBuffer[shaderType][id];
        assert(slot.m_structuredBuffer);

        return slot.m_buffer;
    }

    void UnmapStructuredBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        assert(id < MaxStorageBufferID);
        assert(shaderType < num_ShaderType);

        StructuredBufferSlotData& slot = m_structuredBuffer[shaderType][id];
        assert(slot.m_structuredBuffer);

        void* pBytes = device->Map(slot.m_structuredBuffer);
        memcpy(pBytes, slot.m_buffer, slot.m_num);
        device->Unmap(slot.m_structuredBuffer);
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
        static const size_t MaxSlots = Device::MaxShaderSlots;
        ID3D11ShaderResourceView* srv[MaxSlots];
        ID3D11SamplerState*       sampler[MaxSlots];

        for (int t = 0; t < num_ShaderType; ++t)
        {
            const std::vector<MaterialSlot>& slots = m_materialSlots.m_slots[t];

#if 0 // removed so we always set globals
            if (slots.size())
#endif
            {
                device->GetGlobalShaderResources((ShaderType)t, srv, sampler, MaxSlots);

                if (t == ShaderType_Frag)
                {
                    for (int s = 0; s < MaxStorageBufferID; ++s)
                    {
                        DX11StructuredBuffer* deviceStructuredBuffer = (DX11StructuredBuffer*)(m_structuredBuffer[t][s].m_structuredBuffer);
                        if (deviceStructuredBuffer)
                        {
                            size_t index = s + StructuredBufferOffset;
                            assert(index < Device::MaxShaderSlots);
                            srv[index] = deviceStructuredBuffer->m_shaderResourceView;
                        }
                    }
                }

                assert(slots.size() <= MaxSlots);
                for (int s = 0; s < slots.size(); ++s)
                {
                    if (slots[s].m_texture)
                    {
                        assertm(srv[s] == nullptr, "clash between structured buffer and texture, both use T slots");

                        srv[s] =     ((DX11Texture*)slots[s].m_texture)->m_shaderResourceView;
                        sampler[s] = ((DX11TextureSampler*)slots[s].m_sampler)->m_samplerState;
                    }
                }

                device->SetShaderResources((ShaderType)t, srv, sampler, MaxSlots);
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

    struct StructuredBufferSlotData
    {
        ~StructuredBufferSlotData()
        {
            delete[] m_buffer;
        }

        StructuredBuffer*   m_structuredBuffer;
        void*               m_buffer;
        size_t              m_num;
    };
    static const int MaxStorageBufferID = 6;
    StructuredBufferSlotData m_structuredBuffer[num_ShaderType][MaxStorageBufferID];

    static const int StructuredBufferOffset = 10;
};