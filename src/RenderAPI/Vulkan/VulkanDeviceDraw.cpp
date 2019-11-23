#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Abstractions/SwapChain.h"
#include "RenderAPI/Vulkan/Abstractions/CommandBuffer.h"
#include "RenderAPI/Vulkan/Derived/VulkanMaterial.h"

void Device::BeginFrame()
{
    gVulkan.BeginFrame();
}

void Device::BeginView()
{
    //m_frameViewVars = customViewVars ? customViewVars : &m_defaultViewVars;

    /*
    // cheeky fixup as data is non-const (we could copy data instead)
    if (customViewVars)
    {
    if (customViewVars->m_depthStencilTexture == NULL)
    customViewVars->m_depthStencilTexture = m_defaultViewVars.m_depthStencilTexture;
    if (customViewVars->m_deferredLighting == NULL)
    customViewVars->m_deferredLighting = m_defaultViewVars.m_deferredLighting;
    }
    else
    {
    m_defaultViewVars.m_renderTargetTexture = m_effectStack->GetHead(this);
    }

    #ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->SetupMainPass(m_frameViewVars->m_depthStencilTexture);
    #else
    // set the render target as the back buffer
    assert(m_depthStencilTexture);

    Texture* head = m_effectStack->GetHead(this);
    Texture* mrt[] = { head };
    SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_depthStencilTexture);

    ClearRenderTarget(head, NULL);
    #endif

    ClearCurrentDepthStencil();

    Line::BeginFrame();
    Locators::BeginFrame();*/
    /*Sphere::BeginFrame();*/
    for (DeviceInitable* initable : m_initables)
        initable->BeginView(this);
}

void Device::EndView()
{

}

void Device::Present(bool isQuitting)
{
    // TODO: remainder of this needs 1/ fixing 2/ moving to DebugRender()
    /*
    #ifdef NDEBUG
    #else
    if (m_depthStencilStateStack.size() != 1)
    {
    char buf[256];
    for (std::vector<DepthStencilStateAndStencilRef>::const_iterator iter = m_depthStencilStateStack.begin(); iter != m_depthStencilStateStack.end(); ++iter)
    {
    const DepthStencilStateAndStencilRef& ref = *iter;
    DepthStencilState* state = ref.m_state;
    DX11DepthStencilState* dxState = (DX11DepthStencilState*)state;

    GetDebugObjectName(dxState->m_state, buf, sizeof(buf));
    }
    assert(false);
    }
    #endif

    m_effectStack->Render(this);

    // render anything which should happen after the deferred render (eg. debug things)
    {
    ScopedDebugEvent overlay(this, "Debug overlay");

    // TODO: possibly SetRenderTargets() should ALWAYS do this?
    ClearShaderResources();

    // explicitly set back buffer and depth stencil
    Texture* mrt[] = { m_backBuffer };
    SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_mainDepthStencilTexture);

    //PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

    Line::RenderAll();
    Locators::RenderAll();*/

    /*PushRasteriserState(m_wireframeRasteriserState);
    Sphere::RenderAll();
    PopRasteriserState();

    //PopDepthStencilState();
    }

    #ifdef DEBUG_DISABLE_FPS_CAP
    m_swapChain->Present(0, 0);
    #else
    m_swapChain->Present(1, 0);
    #endif
    */

    gVulkan.Present(isQuitting);
}

static void PreDraw()
{
    // previously Device::SetMaterial() used to bind the material, with the heavy caveat that you always had to follow the flow
    // - SetObjectRenderData(): calls gVulkan.m_objectMatrixUniformChain.Update(), which increases offset
    // - SetMaterial(): which called Bind(), which uses the offset of pDynamicOffsets
    // - Draw*()
    // however, Water is a post-process which calls SetObjectRenderData(), breaking that flow.
    //
    // although the below logic is no less efficient, possibly it could become more efficient (eg. only setting some of the sets, maybe from dirty flags)
    // in the case where we're drawing multiple objects without changing material.
    //
    // possibly more desirable would be to consistently reorder calls into the more sensible
    // - SetMaterial()
    // - SetObjectRenderData()
    // - Draw()
    // then we can just do the CMD_BindDescriptorSetsToCurrentPipeline() in SetObjectRenderData(), where we know it's changing
    // however: this falls down for things which *don't* SetObjectRenderData(), eg. Pass
    // at least with the logic in Draw(), we know that this will always be called

    // TODO: consider reworking this, but see above
    gVulkan.m_currMaterial->Bind();
}

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
    PreDraw();

    /*m_immediateContext->Draw(vertexCount, startVertexLocation);*/
    gVulkan.m_currCommandBuffer->Draw(vertexCount);
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
    PreDraw();

    /*m_immediateContext->DrawIndexed(vertexCount, startIndexLocation, baseVertexLocation);*/
    gVulkan.m_currCommandBuffer->DrawIndexed(vertexCount); // am i actually getting a vertex count or index count? (pretty sure it's an index count)
}

