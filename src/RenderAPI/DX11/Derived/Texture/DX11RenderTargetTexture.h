#pragma once
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"

class DX11RenderTargetTexture : public DX11Texture
{
public:
    static const size_t MaxMipLevels = 16;
    static const size_t MaxArraySlice = 16;
    static const size_t RTVArraySize = MaxArraySlice * MaxMipLevels;
    
    ID3D11RenderTargetView* m_renderTargetView[RTVArraySize]; // bit large really >_<
    DXGI_FORMAT m_format;

    DX11RenderTargetTexture(const std::string& name, DXGI_FORMAT format, UINT width, UINT height, UINT depth, UINT numMips, UINT numArray, const Type type, const bool isBackBuffer)
        :   DX11Texture(name, width, height, depth, numMips, numArray, type, isBackBuffer ? Flag_Present : Flag_None, isBackBuffer)
        ,   m_format(format)
    {

    }

    static const size_t MipAndArrayToIndex(const size_t mipLevel, const size_t arrayIndex)
    {
        assert(mipLevel < MaxMipLevels);
        assert(arrayIndex < MaxArraySlice);
        return arrayIndex * MaxMipLevels + mipLevel;
    }

protected:
    ~DX11RenderTargetTexture()
    {
        for (uint32_t i = 0; i < RTVArraySize; ++i)
            if (m_renderTargetView[i])
                m_renderTargetView[i]->Release();
    }

public:
    static DX11RenderTargetTexture* Create(
        ID3D11Device* device, 
        const std::string& name, 
        ID3D11Resource* resource,
        ID3D11ShaderResourceView* shaderResourceView, 
        ID3D11RenderTargetView** renderTargetView,
        const DXGI_FORMAT format,
        const UINT width, const UINT height, const UINT depth, 
        const UINT numMips, const UINT numArray,
        const Type type, const bool isBackBuffer)
    {
        assert(shaderResourceView || isBackBuffer);
        assert(renderTargetView);

        DX11RenderTargetTexture* deviceTexture = new DX11RenderTargetTexture(name, format, width, height, depth, numMips, numArray, type, isBackBuffer);
        deviceTexture->m_resource = resource;
        deviceTexture->m_shaderResourceView = shaderResourceView;
        for (uint32_t i = 0; i < RTVArraySize; ++i)
            deviceTexture->m_renderTargetView[i] = renderTargetView[i];
        return deviceTexture;
    }
};