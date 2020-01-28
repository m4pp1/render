#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureView.h"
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
        UINT numMips, UINT numArray, 
        DXGI_FORMAT dxgiFormat, const Type type, UINT flags, bool isBackBuffer, 
        ID3D11Resource* resource)
        : Texture(name, width, height, depth, numMips, numArray, type, flags)
        , m_resource(resource)
        , m_dxgiFormat(dxgiFormat)
        , m_isBackBuffer(isBackBuffer)
    {
        TextureManager::Register(this);

        if (!strcmp(GetName().c_str(), "halfdepths1"))
            m_isBackBuffer = m_isBackBuffer;

        if (IsReadable())
            CreateDefaultSRV();
    }

    // TODO: probably add a GetDefaultSRV(), i worry i'll overuse it though

    ID3D11ShaderResourceView* GetSRV(const TextureViewData& data)
    {
        ID3D11ShaderResourceView* srv = Find(data);

        if (!srv)
        {
            srv = CreateSRV(data);
            m_dataToSRV[data] = srv;
        }

        return srv;
    }

protected:
    ~DX11Texture()
    {
        if (IsReadable())
        {
            for (std::pair<const TextureViewData, ID3D11ShaderResourceView*>& data : m_dataToSRV)
                data.second->Release();
        }

        m_resource->Release();
    }

    void CreateDefaultSRV()
    {
        TextureViewData data;
        data.m_arrayIndex = -1;
        data.m_mipSlice = -1;
        m_dataToSRV[data] = CreateSRV(data);
    }

private:
    ID3D11ShaderResourceView* CreateSRV(const TextureViewData& data);

    ID3D11ShaderResourceView* Find(const TextureViewData& find) const
    {
        assertm(IsReadable(), "this resource shouldn't have to attempt to create SRVs");

#if 0
        TDataToSRV::const_iterator iter = std::find(m_dataToSRV.begin(), m_dataToSRV.end(), find);
        return (iter != m_dataToSRV.end()) ? iter->second : nullptr;
#else
        for (const std::pair<const TextureViewData, ID3D11ShaderResourceView*>& data : m_dataToSRV)
            if (data.first == find)
                return data.second;
        return nullptr;
#endif
    }

    const bool IsReadable() const
    {
        if (m_isBackBuffer)
            return false;

        if (GetType() == Texture::StagingRead || GetType() == Texture::StagingWrite)
            return false;

        return true;
    }

    ID3D11Resource* m_resource;
    DXGI_FORMAT m_dxgiFormat;
    bool m_isBackBuffer;

    typedef std::map<TextureViewData, ID3D11ShaderResourceView*> TDataToSRV; // clearly a map is a bit mad, but it's a start
    TDataToSRV m_dataToSRV;

public:
    static DX11Texture* Create(ID3D11Device* device, const std::string& name, ID3D11Resource* resource, const UINT width, const UINT height, const UINT depth, UINT numMips, UINT numArray, DXGI_FORMAT format, const Type type, const UINT flags)
    {
        return new DX11Texture(name, width, height, depth, numMips, numArray, format, type, flags, false, resource);
    }
};