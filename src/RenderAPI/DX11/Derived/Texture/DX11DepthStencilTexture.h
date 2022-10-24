#pragma once
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"

class DX11DepthStencilTexture : public DX11Texture
{
public:
    // TODO: private with accessors?
    ID3D11DepthStencilView*   m_depthStencilView;
    ID3D11DepthStencilView*   m_depthStencilViewReadOnly;
    ID3D11ShaderResourceView* m_stencilView;

    DX11DepthStencilTexture(
        const std::string& name, 
        UINT width, UINT height, 
        UINT numMips, UINT numLayers, // TODO: while this does correctly now set up the texture with multiple layers, none of the views handle it :P
        const DXGI_FORMAT dxgiFormat, const Type type,
        ID3D11Resource* resource)
        : DX11Texture(name, width, height, 1, numMips, numLayers, dxgiFormat, type, Flag_None, false, resource)
    {
    }

protected:
    ~DX11DepthStencilTexture()
    {
        m_depthStencilView->Release();
        m_depthStencilViewReadOnly->Release();
    }

public:
    static DX11DepthStencilTexture* Create(
        ID3D11Device* device,
        const std::string& name,
        ID3D11Resource* resource,
        ID3D11DepthStencilView* depthStencilView,
        ID3D11DepthStencilView* depthStencilViewReadOnly,
        ID3D11ShaderResourceView* stencilView,
        const UINT width, const UINT height, 
        const UINT numMips, const UINT numLayers,
        const DXGI_FORMAT dxgiFormat, const Type type)
    {
        assert(depthStencilView);

        // TODO: pass params in instead of setting externally?
        DX11DepthStencilTexture* deviceTexture = new DX11DepthStencilTexture(name, width, height, numMips, numLayers, dxgiFormat, type, resource);
        deviceTexture->m_depthStencilView = depthStencilView;
        deviceTexture->m_depthStencilViewReadOnly = depthStencilViewReadOnly; // for use with OMSetRenderTargets() when we want to sample depth elsewhere
        deviceTexture->m_stencilView = stencilView;
        return deviceTexture;
    }
};