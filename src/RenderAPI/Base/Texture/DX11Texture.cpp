#include "stdafx.h"
#include "RenderAPI/DX11/Derived/Texture/DX11Texture.h"
#include "RenderAPI/DX11/DX11Globals.h"
#include "RenderAPI/DX11/DX11Debug.h"

ID3D11ShaderResourceView* CreateTextureViewResource(DX11Texture* owner, const TextureViewData& data)
{
    D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
    srViewDesc.Format = owner->m_dxgiFormat;

    UINT topMip  = (data.m_mipSlice == -1) ?  0  : data.m_mipSlice;
    UINT numMips = (data.m_mipSlice == -1) ? (UINT)-1 : 1;

    UINT firstArraySlice = (data.m_arrayIndex == -1) ?  0  : data.m_arrayIndex;
    UINT arraySize       = (data.m_arrayIndex == -1) ? (UINT)-1 : 1;

    if (owner->GetDepth() > 1)
    {
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
        srViewDesc.TextureCube.MipLevels = numMips;
        srViewDesc.TextureCube.MostDetailedMip = topMip;
    }
    else if (arraySize > 1)
    {
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        srViewDesc.Texture2DArray.MostDetailedMip = topMip;
        srViewDesc.Texture2DArray.MipLevels = numMips;
        srViewDesc.Texture2DArray.FirstArraySlice = firstArraySlice;
        srViewDesc.Texture2DArray.ArraySize = arraySize;
    }
    else
    {
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srViewDesc.Texture2D.MipLevels = numMips;
        srViewDesc.Texture2D.MostDetailedMip = topMip;
    }

    ID3D11ShaderResourceView* dxShaderResourceView = nullptr;

    HRESULT hr = gDX11.m_device->CreateShaderResourceView(owner->m_resource, &srViewDesc, &dxShaderResourceView);
    assert(SUCCEEDED(hr));

    SetDebugObjectName(dxShaderResourceView, owner->GetName().c_str()); // TODO: really this should reflect what exactly we're viewing

    return dxShaderResourceView;
}

void DestroyTextureViewResource(DX11Texture* owner, ID3D11ShaderResourceView* view)
{
    view->Release();
}
