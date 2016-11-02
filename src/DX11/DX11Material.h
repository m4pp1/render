#pragma once
#include "stdafx.h"
#include "Material/Material.h"
#include "DX11/DX11Texture.h"
#include "DX11/DX11TextureSampler.h"

class DX11Material : public Material
{
public:
    DX11Material(const MaterialSetup& setup)
        : Material(setup)
    {
    }

    enum TextureSlot
    {
        // TODO: support for more than one diffuse texture?
        TextureSlot_Diffuse0 = 0,
        TextureSlot_Normal0,
        TextureSlot_Height0,
    };

    void Set(ID3D11DeviceContext* context)
    {
        SetHelper(context, TextureSlot_Diffuse0, m_diffuseSampler, m_diffuseTexture);
        SetHelper(context, TextureSlot_Normal0, m_normalSampler, m_normalTexture);
        SetHelper(context, TextureSlot_Height0, m_heightSampler, m_heightTexture);
    }

private:
    void SetHelper(ID3D11DeviceContext* context, TextureSlot slot, TextureSampler* sampler, Texture* texture)
    {
        DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;
        DX11Texture* nativeTexture = (DX11Texture*)texture;
        if (texture)
        {
            context->PSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);
            context->PSSetShaderResources((UINT)slot, 1, &nativeTexture->m_view);
        }
    }
};