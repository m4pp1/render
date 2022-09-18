#pragma once
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include <d3d11.h>

class DX11TextureSampler : public TextureSampler
{
public:
    ID3D11SamplerState* m_samplerState;

    ~DX11TextureSampler()
    {
        m_samplerState->Release();
    }

    static D3D11_TEXTURE_ADDRESS_MODE Convert(const TextureSamplerSetup::Addressing addressing)
    {
        switch (addressing)
        {
        case TextureSamplerSetup::Addressing_Wrap:     return D3D11_TEXTURE_ADDRESS_WRAP;
        case TextureSamplerSetup::Addressing_Clamp:    return D3D11_TEXTURE_ADDRESS_CLAMP;
        case TextureSamplerSetup::Addressing_Mirror:   return D3D11_TEXTURE_ADDRESS_MIRROR;
        case TextureSamplerSetup::Addressing_Border:   return D3D11_TEXTURE_ADDRESS_BORDER;
        }

        assert(0);
        return (D3D11_TEXTURE_ADDRESS_MODE)0;
    }
    
    static DX11TextureSampler* Create(ID3D11Device* device, const TextureSamplerSetup& setup)
    {
        D3D11_SAMPLER_DESC samplerDesc = {};
        samplerDesc.Filter = setup.m_interpolate ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : D3D11_FILTER_MIN_MAG_MIP_POINT; // good?

        samplerDesc.AddressU = Convert(setup.m_uAddressing);
        samplerDesc.AddressV = Convert(setup.m_vAddressing);
        samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        samplerDesc.MipLODBias = 0;
        samplerDesc.MaxAnisotropy = 1;
        samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        samplerDesc.MinLOD = 0;
        samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
        glm::vec4 borderColour(0, 0, 0, 1);
        switch (setup.m_border)
        {
        case TextureSamplerSetup::Border_OpaqueBlack:   borderColour = glm::vec4(0, 0, 0, 1);   break;
        case TextureSamplerSetup::Border_OpaqueWhite:   borderColour = glm::vec4(1, 1, 1, 1);   break;
        default:
            assert(false);
        }
        memcpy(samplerDesc.BorderColor, &borderColour, sizeof(glm::vec4));

        ID3D11SamplerState* dxSamplerState;
        HRESULT hr = device->CreateSamplerState(&samplerDesc, &dxSamplerState);

        if (SUCCEEDED(hr))
        {
            DX11TextureSampler* deviceSampler = new DX11TextureSampler;
            deviceSampler->m_samplerState = dxSamplerState;
            return deviceSampler;
        }

        assert(false);
        return NULL;
    }
};