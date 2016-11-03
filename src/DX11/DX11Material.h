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
        TextureSlot_Specular0,
        TextureSlot_Height0,
        TextureSlot_Reflect0,
    };

    void Set(ID3D11DeviceContext* context)
    {
        SetHelper(context, TextureSlot_Diffuse0, m_diffuse.Get());
        SetHelper(context, TextureSlot_Normal0, m_normal.Get());
        SetHelper(context, TextureSlot_Specular0, m_specular.Get());
        SetHelper(context, TextureSlot_Height0, m_height.Get());
        SetHelper(context, TextureSlot_Reflect0, m_reflect.Get());
    }

private:
    void SetHelper(ID3D11DeviceContext* context, TextureSlot textureSlot, const MaterialSlot* materialSlot)
    {
        if (materialSlot)
        {
            DX11TextureSampler* nativeSampler = (DX11TextureSampler*)materialSlot->m_sampler;
            DX11Texture* nativeTexture = (DX11Texture*)materialSlot->m_texture;

            context->PSSetSamplers((UINT)textureSlot, 1, &nativeSampler->m_samplerState);
            context->PSSetShaderResources((UINT)textureSlot, 1, &nativeTexture->m_view);
        }
    }
};