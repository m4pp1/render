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

bool m_debugWireframe = false; // TODO: this needs reimplementing in platform neutral code anyway

void Device::BeginScenePass(const SceneRenderPass sceneRenderPass)
{
    m_debugWireframe = (GetAsyncKeyState('Z') != 0); // TODO: move to start of frame, or something

    if (m_debugWireframe)
    {
        PipelineStateVariant wireframe;
        wireframe.m_forceWireframe = true;

        // TODO: if SceneRenderPass_SkyBox, we need to clear but also retain the clear values we'd have had at startup
        // failing that, we need to comment out 'hasSkyBox = true;' in render.cpp
        PushPipelineStateVariant(wireframe); 
    }
}

void Device::EndScenePass()
{
    if (m_debugWireframe)
        PopPipelineStateVariant();
}

void Device::RebuildAllShaders()
{
    Log("Rebuilding shaders...\n");

    Mesh::RebuildAllShaders(this);
}
