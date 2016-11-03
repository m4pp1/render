#pragma once
#include "stdafx.h"
#include "Texture/Texture.h"
#include "Device.h"
#include <d3d11.h>

class DX11Texture : public Texture
{
public:
    ID3D11ShaderResourceView* m_view;

    DX11Texture(const std::string& name, UINT width, UINT height)
        :   Texture(name, width, height)
    {

    }

    ~DX11Texture()
    {
        m_view->Release();
    }

    static DX11Texture* Create(ID3D11Device* device, const std::string& name, ID3D11ShaderResourceView* view, const UINT width, const UINT height)
    {
        assert(view);

        DX11Texture* deviceTexture = new DX11Texture(name, width, height);
        deviceTexture->m_view = view;
        return deviceTexture;
    }
};