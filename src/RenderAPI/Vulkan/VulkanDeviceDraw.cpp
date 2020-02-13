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

    ClearCurrentDepthStencil();*/

    for (DeviceInitable* initable : m_initables)
        initable->BeginView(this);
}

void Device::EndView()
{

}

void Device::Present(bool isQuitting)
{
    return gVulkan.Present(isQuitting);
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

    if (gVulkan.UseStateCaching)
    {
        if (gVulkan.m_lastState.m_material == gVulkan.m_currMaterial)
            return;
        else
            gVulkan.m_lastState.m_material = gVulkan.m_currMaterial;
    }

    // TODO: consider reworking this, but see above
    if (gVulkan.m_currMaterial) // DebugLine, DebugLocator, DebugBounds don't have a material
        gVulkan.m_currMaterial->Bind();
}

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
    PreDraw();

    gVulkan.m_currCommandBuffer->Draw(vertexCount);
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
    PreDraw();

    gVulkan.m_currCommandBuffer->DrawIndexed(vertexCount); // am i actually getting a vertex count or index count? (pretty sure it's an index count)
}
