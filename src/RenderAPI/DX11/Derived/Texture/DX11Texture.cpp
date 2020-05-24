#include "stdafx.h"
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/DX11/DX11Debug.h"

void DX11Texture::CreateTextureViewResource(const TextureViewData& data, ID3D11ShaderResourceView** view)
{
    D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
    srViewDesc.Format = m_dxgiFormat;

    uint32_t baseMip, numMips, baseLayer, numLayers;
    data.ParseToWildcard(baseMip, numMips, baseLayer, numLayers);

    if (GetDepth() > 1)
    {
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
        srViewDesc.TextureCube.MipLevels = numMips;
        srViewDesc.TextureCube.MostDetailedMip = baseMip;
    }
    else if (GetType() == Texture::CubeMap)
    {
        srViewDesc.ViewDimension = D3D_SRV_DIMENSION_TEXTURECUBE;
        srViewDesc.TextureCube.MostDetailedMip = baseMip;
        srViewDesc.TextureCube.MipLevels = numMips;
    }
    else if (numLayers > 1 && GetNumLayers() > 1)
    {
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        srViewDesc.Texture2DArray.MostDetailedMip = baseMip;
        srViewDesc.Texture2DArray.MipLevels = numMips;
        srViewDesc.Texture2DArray.FirstArraySlice = baseLayer;
        srViewDesc.Texture2DArray.ArraySize = numLayers;
    }
    else
    {
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srViewDesc.Texture2D.MipLevels = numMips;
        srViewDesc.Texture2D.MostDetailedMip = baseMip;
    }

    *view = nullptr;
    HRESULT hr = gDX11.m_device->CreateShaderResourceView(m_resource, &srViewDesc, view);
    assert(SUCCEEDED(hr));

    SetDebugObjectName(*view, GetName().c_str()); // TODO: really this should reflect what exactly we're viewing
}

void DX11Texture::DestroyTextureViewResource(ID3D11ShaderResourceView* view)
{
    view->Release();
}
