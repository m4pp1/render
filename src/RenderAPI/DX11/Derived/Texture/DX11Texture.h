#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureViewMap.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"
#include <d3d11.h>

class DX11Texture : public Texture
{
public:
    friend class Device;

    DX11Texture(
        const std::string& name,
        UINT width, UINT height, UINT depth,
        UINT numMips, UINT numLayers,
        DXGI_FORMAT dxgiFormat, const Type type, UINT flags, bool isBackBuffer,
        ID3D11Resource* resource)
        : Texture(name, width, height, depth, numMips, numLayers, type, flags)
        , m_resource(resource)
        , m_dxgiFormat(dxgiFormat)
        , m_isBackBuffer(isBackBuffer)
        , m_srvMap(this)
    {
        TextureManager::Register(this);

        if (!strcmp(GetName().c_str(), "halfdepths1"))
            m_isBackBuffer = m_isBackBuffer;

        if (IsReadable())
        {
            // create default srv
            TextureViewData data;
            data.m_layerIndex = -1;
            data.m_mipIndex = -1;

            GetSRV(data);
        }
    }

    // TODO: probably add a GetDefaultSRV(), i worry i'll overuse it though

    ID3D11ShaderResourceView* GetSRV(const TextureViewData& data)
    {
        assert(IsReadable());
        return m_srvMap.Get(data);
    }

    // methods for TextureViewMap<> (shame they have to be public)
    void CreateTextureViewResource(const TextureViewData& data, ID3D11ShaderResourceView** view);
    void DestroyTextureViewResource(ID3D11ShaderResourceView* data);

protected:
    ~DX11Texture()
    {
        m_srvMap.Release();
        m_resource->Release();
    }

protected:
    ID3D11Resource* m_resource;
    DXGI_FORMAT m_dxgiFormat;   // format the resource was created in. if we want variants for RTV, like stencil then this needs renaming

private:
    const bool IsReadable() const
    {
        if (m_isBackBuffer)
            return false;

        if (GetType() == Texture::StagingRead || GetType() == Texture::StagingWrite)
            return false;

        return true;
    }

    bool m_isBackBuffer;

    TextureViewMap<DX11Texture, ID3D11ShaderResourceView*, ID3D11ShaderResourceView*> m_srvMap;

public:
    static DX11Texture* Create(ID3D11Device* device, const std::string& name, ID3D11Resource* resource, const UINT width, const UINT height, const UINT depth, UINT numMips, UINT numLayers, DXGI_FORMAT format, const Type type, const UINT flags)
    {
        return new DX11Texture(name, width, height, depth, numMips, numLayers, format, type, flags, false, resource);
    }
};