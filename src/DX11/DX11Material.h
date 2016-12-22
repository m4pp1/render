#pragma once
#include "stdafx.h"
#include "Material/Material.h"
#include "DX11/Texture/DX11Texture.h"
#include "DX11/Texture/DX11TextureSampler.h"

class DX11Material : public Material
{
public:
    DX11Material(const MaterialSetup& setup)
        : Material(setup)
    {
    }

    void Set(ID3D11DeviceContext* context)
    {
        for (unsigned int i = 0; i < num_MaterialSlotID; ++i)
        {
            const MaterialSlotData* slotData = GetMaterialSlotData((MaterialSlotID)i);

            if (slotData)
            {
                DX11TextureSampler* nativeSampler = (DX11TextureSampler*)slotData->m_sampler;
                DX11Texture* nativeTexture = (DX11Texture*)slotData->m_texture;

                context->PSSetSamplers((UINT)i, 1, &nativeSampler->m_samplerState);
                context->PSSetShaderResources((UINT)i, 1, &nativeTexture->m_shaderResourceView);
            }
        }
    }
};