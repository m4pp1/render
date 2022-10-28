#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Derived/Texture/DX11TextureSampler.h"
#include "RenderAPI/DX11/Derived/Buffer/DX11StructuredBuffer.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "System/Log.h"

class DX11Material : public Material
{
public:
    // note: dx seems a bit more aggressive about stripping unreferenced resources, so there are a few defensive ifs
    DX11Material(Device* device, const MaterialSetup& materialSetup/*, const MaterialSlots& materialSlots*/, ID3D11ShaderReflection** reflectionPtrs)
        : Material(materialSetup/*, materialSlots*/)
    {
        //Log("Create material %s\n", materialSetup.m_name.c_str());

        for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            ID3D11ShaderReflection* reflection = reflectionPtrs[shaderType];
            HRESULT hResult;

            D3D11_SHADER_DESC shaderDesc;
            hResult = reflection->GetDesc(&shaderDesc);
            assert(SUCCEEDED(hResult));

#ifdef DEBUG_REFLECTION_DUMP
            for (UINT i = 0; i < shaderDesc.BoundResources; ++i)
            {
                D3D11_SHADER_INPUT_BIND_DESC bindDesc;
                hResult = reflection->GetResourceBindingDesc(i, &bindDesc);
                hResult = hResult;

                Log("- %s %d %s\n", shaderType == ShaderType_Vert ? "VP" : "FP", bindDesc.BindPoint, bindDesc.Name);
            }
#endif
        }

        // constant buffers
        for (const MaterialSetup::ConstantBufferSetup& cbSetup : materialSetup.m_constantBufferSetup)
        {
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

            D3D11_SHADER_INPUT_BIND_DESC bindDesc;
            HRESULT hRes = reflectionPtrs[cbSetup.m_shaderType]->GetResourceBindingDescByName(cbSetup.m_bufferName, &bindDesc);
            if (SUCCEEDED(hRes))
            {
                assert(bindDesc.Type == D3D_SIT_CBUFFER);

                ConstantBufferSlotData slot;
                slot.m_name = cbSetup.m_bufferName;
                slot.m_shaderType = cbSetup.m_shaderType;
                slot.m_bindPoint = bindDesc.BindPoint;

                slot.m_num = cbSetup.m_num;
                slot.m_buffer = new unsigned char[cbSetup.m_num];
                memcpy(slot.m_buffer, cbSetup.m_bytes, cbSetup.m_num);
                slot.m_constantBuffer = static_cast<DX11ConstantBuffer*>(DX11ConstantBuffer::Create(gDX11.m_device, ResourceName(resName), cbSetup.m_bytes, (UINT)cbSetup.m_num, true));

                m_constantBuffers.push_back(slot);
            }
        }

        // storage buffers
        for (const MaterialSetup::StorageBufferSetup& sbSetup : materialSetup.m_storageBufferSetup)
        {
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

            D3D11_SHADER_INPUT_BIND_DESC bindDesc;
            HRESULT hRes = reflectionPtrs[sbSetup.m_shaderType]->GetResourceBindingDescByName(sbSetup.m_bufferName, &bindDesc);
            if (SUCCEEDED(hRes))
            {
                assert(bindDesc.Type == D3D_SIT_STRUCTURED);

                StructuredBufferSlotData slot;
                slot.m_name = sbSetup.m_bufferName;
                slot.m_shaderType = sbSetup.m_shaderType;
                slot.m_bindPoint = bindDesc.BindPoint;

                slot.m_num = sbSetup.m_structSize * sbSetup.m_numStructs;
                slot.m_buffer = new unsigned char[slot.m_num];
                slot.m_structuredBuffer = static_cast<DX11StructuredBuffer*>(device->CreateStructuredBuffer(ResourceName(resName), nullptr, (Device::GlobalBufferType) - 1, (UINT)sbSetup.m_structSize, (UINT)sbSetup.m_numStructs, true));

                m_structuredBuffers.push_back(slot);
            }
        }

        // textures
        for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            for (const MaterialTextureSetup& textureSetup : materialSetup.m_textures[shaderType])
            {
                if (textureSetup.m_skipDescriptorWrite)
                {
                }
                else
                {
                    D3D11_SHADER_INPUT_BIND_DESC bindDesc;
                    HRESULT hRes = reflectionPtrs[shaderType]->GetResourceBindingDescByName(textureSetup.m_materialSlotName, &bindDesc);
                    if (SUCCEEDED(hRes))
                    {
                        assert(bindDesc.Type == D3D_SIT_TEXTURE);

                        TextureSlotData slot;
                        slot.m_name = textureSetup.m_materialSlotName;
                        slot.m_bindPoint = bindDesc.BindPoint;
                        slot.m_texture = static_cast<DX11Texture*>(textureSetup.m_existingTexture);
                        slot.m_viewData = textureSetup.m_viewData;
                        slot.m_sampler = static_cast<DX11TextureSampler*>(Device::Get()->CreateTextureSampler(textureSetup.m_sampler));
                        slot.m_stencilRead = textureSetup.m_stencilRead;

                        m_textures[shaderType].push_back(slot);

                        TextureManager::AddRef(slot.m_texture);
                    }
                }
            }
        }

        // custom samplers
        for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        {
            for (const MaterialSetup::CustomSamplerSetup& csSetup : materialSetup.m_customSamplerSetup)
            {
                // TODO: samplers don't currently have (debug) names (not to be confused with the m_bufferName we bind them into)
                //std::string resName(materialSetup.m_name);
                //resName.append("VSB");

                D3D11_SHADER_INPUT_BIND_DESC bindDesc;
                HRESULT hRes = reflectionPtrs[ShaderType_Frag]->GetResourceBindingDescByName(csSetup.m_bufferName, &bindDesc); // NOTE: hardcoded Frag, StorageBufferSetup uses m_shaderType
                if (SUCCEEDED(hRes))
                {
                    assert(bindDesc.Type == D3D_SIT_SAMPLER);

                    CustomSamplerData slot;
                    slot.m_name = csSetup.m_bufferName;
                    slot.m_shaderType = csSetup.m_shaderType;
                    slot.m_bindPoint = bindDesc.BindPoint;
                    slot.m_sampler = static_cast<DX11TextureSampler*>(Device::Get()->CreateTextureSampler(csSetup.m_samplerSetup));

                    m_customSamplers.push_back(slot);
                }
            }
        }

        // TODO: ?!
        //m_pixelConstantBufferCache.m_matSpecularColourShininess = DirectX::XMFLOAT4(0, 0, 0, Device::s_specPowerRangeMin);
    }

    ~DX11Material()
    {
        for (ConstantBufferSlotData& slot : m_constantBuffers)
            slot.Release();

        for (StructuredBufferSlotData& slot : m_structuredBuffers)
            slot.Release();

        for (size_t t = 0; t < num_ShaderType; ++t)
            for (TextureSlotData& slot : m_textures[t])
                slot.Release();
    }

    const size_t GetUniformBufferHandle(const ShaderType shaderType, const char* name) const
    {
        int index = 0;
        for (const ConstantBufferSlotData& slot : m_constantBuffers)
        {
            if (slot.m_shaderType == shaderType && slot.m_name == name)
                return index;

            ++index;
        }

        assertm(false, "%s material failed lookup of shaderType %d uniform buffer %s (bad name? no references?)", GetName().c_str(), shaderType, name);
        return -1;
    }

    // returns our local buffer
    void* MapUniformBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        ConstantBufferSlotData& slot = m_constantBuffers[id];
        assert(slot.m_constantBuffer);

        return slot.m_buffer;
    }

    // copies our local buffer up to the constant buffer
    void UnmapUniformBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        ConstantBufferSlotData& slot = m_constantBuffers[id];

        void* pBytes = gDX11.MapGenericBuffer(slot.m_constantBuffer);
        memcpy(pBytes, slot.m_buffer, slot.m_num);
        gDX11.UnmapGenericBuffer(slot.m_constantBuffer);
    }

    const size_t GetStorageBufferHandle(const ShaderType shaderType, const char* name) const
    {
        int index = 0;
        for (const StructuredBufferSlotData& slot : m_structuredBuffers)
        {
            if (slot.m_shaderType == shaderType && slot.m_name == name)
                return index;

            ++index;
        }

        assert(false);
        return -1;
    }

    void* MapStructuredBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        StructuredBufferSlotData& slot = m_structuredBuffers[id];
        assert(slot.m_structuredBuffer);

        return slot.m_buffer;
    }

    void UnmapStructuredBuffer(Device* device, ShaderType shaderType, const size_t id)
    {
        StructuredBufferSlotData& slot = m_structuredBuffers[id];

        void* pBytes = device->Map(slot.m_structuredBuffer);
        memcpy(pBytes, slot.m_buffer, slot.m_num);
        device->Unmap(slot.m_structuredBuffer);
    }

    void Set(Device* device)
    {
        // constant buffers
        for (const ConstantBufferSlotData& slot : m_constantBuffers)
        {
            if (slot.m_shaderType == ShaderType_Vert)
                gDX11.SetVertexConstantBuffer(slot.m_bindPoint, slot.m_constantBuffer);
            else
                gDX11.SetPixelConstantBuffer(slot.m_bindPoint, slot.m_constantBuffer);
        }

        // shader resources
        static const size_t MaxSlots = DX11Globals::MaxShaderSlots;
        ID3D11ShaderResourceView* srv[MaxSlots];
        ID3D11SamplerState*       sampler[MaxSlots];

        for (int t = 0; t < num_ShaderType; ++t)
        {
#if 0 // removed so we always set globals
            if (slots.size())
#endif
            {
                gDX11.GetGlobalShaderResources((ShaderType)t, srv, sampler, MaxSlots);

                for (const StructuredBufferSlotData& slot : m_structuredBuffers)
                    if (slot.m_shaderType == t)
                        srv[slot.m_bindPoint] = slot.m_structuredBuffer->m_shaderResourceView;

                for (const TextureSlotData& slot : m_textures[t])
                {
                    assertm(srv[slot.m_bindPoint] == nullptr, "clash between structured buffer and texture, both use T slots");

                    if (slot.m_stencilRead)
                    {
                        assert(slot.m_texture->GetType() == Texture::Type::DepthBuffer);
                        srv[slot.m_bindPoint] = static_cast<DX11DepthStencilTexture*>(slot.m_texture)->GetStencilView(slot.m_viewData);
                    }
                    else
                    {
                        srv[slot.m_bindPoint] = slot.m_texture->GetSRV(slot.m_viewData);
                    }

                    sampler[slot.m_bindPoint] = slot.m_sampler->m_samplerState;
                }

                for (const CustomSamplerData& slot : m_customSamplers)
                {
                    if (slot.m_shaderType == t)
                        sampler[slot.m_bindPoint] = slot.m_sampler->m_samplerState;
                }

                gDX11.SetShaderResources((ShaderType)t, srv, sampler, MaxSlots);
            }
        }
    }

    struct ConstantBufferSlotData
    {
        void Release()
        {
            delete[] m_buffer;
            delete m_constantBuffer;
        }

        const char*             m_name;
        ShaderType              m_shaderType;
        UINT                    m_bindPoint;
        DX11ConstantBuffer*     m_constantBuffer;
        void*                   m_buffer;
        size_t                  m_num;
    };
    std::vector<ConstantBufferSlotData> m_constantBuffers;

    struct StructuredBufferSlotData
    {
        void Release()
        {
            delete[] m_buffer;
            delete m_structuredBuffer;
        }

        const char*             m_name;
        ShaderType              m_shaderType;
        UINT                    m_bindPoint;
        DX11StructuredBuffer*   m_structuredBuffer;
        void*                   m_buffer;
        size_t                  m_num;
    };
    std::vector<StructuredBufferSlotData> m_structuredBuffers;

    struct TextureSlotData
    {
        void Release()
        {
            TextureManager::Free(m_texture);
            delete m_sampler;
        }

        const char*         m_name;
        UINT                m_bindPoint; // hopefully we can flatten this away
        DX11Texture*        m_texture;
        TextureViewData     m_viewData;
        DX11TextureSampler* m_sampler;
        bool                m_stencilRead;
    };
    std::vector<TextureSlotData> m_textures[num_ShaderType];

    struct CustomSamplerData
    {
        const char*         m_name;
        ShaderType          m_shaderType;
        UINT                m_bindPoint;
        DX11TextureSampler* m_sampler;
    };
    std::vector<CustomSamplerData> m_customSamplers;
};