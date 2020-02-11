#pragma once
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/Base/Texture/TextureViewMap.h"

class DX11RenderTargetTexture : public DX11Texture
{
public:
    DX11RenderTargetTexture(
        const std::string& name, 
        UINT width, UINT height, UINT depth, 
        UINT numMips, UINT numLayers,
        DXGI_FORMAT format, const Type type, const bool isBackBuffer, 
        ID3D11Resource* resource)
        : DX11Texture(name, width, height, depth, numMips, numLayers, format, type, isBackBuffer ? Flag_Present : Flag_None, isBackBuffer, resource)
        , m_rtvMap(this)
    {
    }

    ID3D11RenderTargetView* GetRTV(const TextureViewData& data)
    {
        return m_rtvMap.Get(data);
    }

    // methods for TextureViewMap<>
    void CreateTextureViewResource(const TextureViewData& data, ID3D11RenderTargetView** view);
    void DestroyTextureViewResource(ID3D11RenderTargetView* data);

protected:
    ~DX11RenderTargetTexture()
    {
        m_rtvMap.Release();
    }

private:
    TextureViewMap<DX11RenderTargetTexture, ID3D11RenderTargetView*, ID3D11RenderTargetView*> m_rtvMap;

public:
    static DX11RenderTargetTexture* Create(
        ID3D11Device* device, 
        const std::string& name, 
        ID3D11Resource* resource,
        //ID3D11RenderTargetView** renderTargetView,
        const UINT width, const UINT height, const UINT depth, 
        const UINT numMips, const UINT numLayers,
        const DXGI_FORMAT format,
        const Type type, const bool isBackBuffer)
    {
        //?assert(shaderResourceView || isBackBuffer);
        //assert(renderTargetView);

        DX11RenderTargetTexture* deviceTexture = new DX11RenderTargetTexture(name, width, height, depth, numMips, numLayers, format, type, isBackBuffer, resource);
        //for (uint32_t i = 0; i < RTVArraySize; ++i)
        //    deviceTexture->m_renderTargetView[i] = renderTargetView[i];
        return deviceTexture;
    }
};