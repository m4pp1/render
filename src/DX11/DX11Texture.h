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

    static DX11Texture* Create(ID3D11Device* device, const std::string& name)
    {
        std::wstring wName;
        wName.assign(name.begin(), name.end()); // thanks http://blog.mijalko.com/2008/06/convert-stdstring-to-stdwstring.html
        ID3D11ShaderResourceView* view = Device::Get()->LoadTexture(wName.c_str()); // possibly a bit weird

        if (view)
        {
            ID3D11Resource* resource = NULL;
            view->GetResource(&resource);

            ID3D11Texture2D* texture2D = NULL;
            resource->QueryInterface<ID3D11Texture2D>(&texture2D);

            D3D11_TEXTURE2D_DESC desc;
            texture2D->GetDesc(&desc);

            texture2D->Release();
            resource->Release();

            DX11Texture* deviceTexture = new DX11Texture(name, desc.Width, desc.Height);
            deviceTexture->m_view = view;
            return deviceTexture;
        }

        return NULL;
    }
};