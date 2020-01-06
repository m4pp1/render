// functions from dx11 awaiting implementation (or deprecation)

#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "Renderer/Mesh/Mesh.h" // DEP_TODO: 
#include "Renderer/Mesh/UnitSphere.h" // DEP_TODO: 
#include "System/Log.h"

void Device::ClearRenderTarget(Texture* texture, float* clearColour4)
{
#if 0
    assert(texture->GetType() == Texture::RenderTarget);

    if (clearColour4 == NULL)
        clearColour4 = g_clearColour;

    DX11RenderTargetTexture* dxTexture = (DX11RenderTargetTexture*)texture;

#ifdef USE_SRGB
    float srgbClearColour4[4];
    bool srgbise = dxTexture->m_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    if (srgbise)
    {
        srgbClearColour4[0] = SRGBiseChannel(clearColour4[0]);
        srgbClearColour4[1] = SRGBiseChannel(clearColour4[1]);
        srgbClearColour4[2] = SRGBiseChannel(clearColour4[2]);
        srgbClearColour4[3] = clearColour4[3];
        clearColour4 = srgbClearColour4;
    }
#endif

    m_immediateContext->ClearRenderTargetView(dxTexture->m_renderTargetView, clearColour4);
#endif
}

void Device::RebuildAllShaders()
{
    Log("Rebuilding shaders...\n");

    Mesh::RebuildAllShaders(this);
}
