#pragma once
#include "stdafx.h"
#include "Texture/Texture.h"
#include "Device.h"
#include <d3d11.h>

class DX11Texture : public Texture
{
public:
    ID3D11ShaderResourceView* m_shaderResourceView;

    DX11Texture(const std::string& name, UINT width, UINT height, const Type type)
        :   Texture(name, width, height, type)
    {

    }

    ~DX11Texture()
    {
        if (m_shaderResourceView) // backbuffer Texture doesn't contain a m_shaderResourceView
            m_shaderResourceView->Release();
    }

    static DX11Texture* Create(ID3D11Device* device, const std::string& name, ID3D11ShaderResourceView* view, const UINT width, const UINT height, const Type type)
    {
        assert(view);

        DX11Texture* deviceTexture = new DX11Texture(name, width, height, type);
        deviceTexture->m_shaderResourceView = view;
        return deviceTexture;
    }
};