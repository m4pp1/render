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

    void Set(ID3D11DeviceContext* context)
    {
        // TODO: support for more than one diffuse texture?
        enum TextureSlot
        {
            TextureSlot_Diffuse0 = 0,
            TextureSlot_Height0,
        };

        DX11TextureSampler* sampler;
        DX11Texture* texture;

        sampler = (DX11TextureSampler*)m_diffuseSampler;
        texture = (DX11Texture*)m_diffuseTexture;
        if (texture)
        {
            context->PSSetSamplers((UINT)TextureSlot_Diffuse0, 1, &sampler->m_samplerState);
            context->PSSetShaderResources((UINT)TextureSlot_Diffuse0, 1, &texture->m_view);
        }

        sampler = (DX11TextureSampler*)m_heightSampler;
        texture = (DX11Texture*)m_heightTexture;
        if (texture)
        {
            context->PSSetSamplers((UINT)TextureSlot_Height0, 1, &sampler->m_samplerState);
            context->PSSetShaderResources((UINT)TextureSlot_Height0, 1, &texture->m_view);
        }
    }
};