#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"
#include <d3d11.h>

class DX11Texture : public Texture
{
public:
    ID3D11ShaderResourceView* m_shaderResourceView;
    ID3D11Resource* m_resource;
    bool m_isBackBuffer;

    DX11Texture(const std::string& name, UINT width, UINT height, UINT depth, UINT numMips, UINT numArray, const Type type, UINT flags, bool isBackBuffer)
        :   Texture(name, width, height, depth, numMips, numArray, type, flags)
        ,   m_isBackBuffer(isBackBuffer)
    {
        TextureManager::Register(this);
    }

protected:
    ~DX11Texture()
    {
        if (m_isBackBuffer == false && GetType() != Texture::StagingRead && GetType() != Texture::StagingWrite)
            m_shaderResourceView->Release();

        m_resource->Release();
    }

public:
    static DX11Texture* Create(ID3D11Device* device, const std::string& name, ID3D11Resource* resource, ID3D11ShaderResourceView* view, const UINT width, const UINT height, const UINT depth, UINT numMips, UINT numArray, const Type type, const UINT flags)
    {
        assert(view || (type == Texture::StagingRead || type == Texture::StagingWrite));

        DX11Texture* deviceTexture = new DX11Texture(name, width, height, depth, numMips, numArray, type, flags, false);
        deviceTexture->m_resource = resource;
        deviceTexture->m_shaderResourceView = view;
        return deviceTexture;
    }
};