#pragma once
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/Base/Texture/TextureViewMap.h"

class DX11DepthStencilTexture : public DX11Texture
{
public:
    DX11DepthStencilTexture(
        const std::string& name, 
        UINT width, UINT height, 
        UINT numMips, UINT numLayers, // TODO: while this does correctly now set up the texture with multiple layers, none of the views handle it :P
        const DXGI_FORMAT dxgiFormat, const Type type,
        ID3D11Resource* resource)
        : DX11Texture(name, width, height, 1, numMips, numLayers, dxgiFormat, type, Flag_None, false, resource)
        , m_resourcesMap(this)
    {
    }

    struct Resources
    {
        ID3D11DepthStencilView* m_depthStencilView;
        ID3D11DepthStencilView* m_depthStencilViewReadOnly;
        ID3D11ShaderResourceView* m_stencilView;
    };

    ID3D11DepthStencilView* GetDSV(const TextureViewData& data)
    {
        return m_resourcesMap.Get(data).m_depthStencilView;
    }

    ID3D11DepthStencilView* GetReadOnlyDSV(const TextureViewData& data)
    {
        return m_resourcesMap.Get(data).m_depthStencilViewReadOnly;
    }

    ID3D11ShaderResourceView* GetStencilView(const TextureViewData& data)
    {
        return m_resourcesMap.Get(data).m_stencilView;
    }

    // methods for TextureViewMap<>
    void CreateTextureViewResource(const TextureViewData& data, Resources* view);
    void DestroyTextureViewResource(Resources& data);

protected:
    ~DX11DepthStencilTexture()
    {
        m_resourcesMap.Release();
    }

private:
    TextureViewMap<DX11DepthStencilTexture, Resources, const Resources&> m_resourcesMap;

public:
    static DX11DepthStencilTexture* Create(
        ID3D11Device* device,
        const std::string& name,
        ID3D11Resource* resource,
        const UINT width, const UINT height, 
        const UINT numMips, const UINT numLayers,
        const DXGI_FORMAT dxgiFormat, const Type type)
    {
        // TODO: pass params in instead of setting externally?
        DX11DepthStencilTexture* deviceTexture = new DX11DepthStencilTexture(name, width, height, numMips, numLayers, dxgiFormat, type, resource);
        return deviceTexture;
    }
};