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

void Device::BeginView(const bool runInitables)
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

    if (runInitables)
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

void Device::EnablePerDrawVertexCounting(bool enable)
{
    gVulkan.m_enablePerDrawVertexCounting = enable;
}

void Device::Draw(uint vertexCount, uint startVertexLocation)
{
    gVulkan.m_currCommandBuffer->Draw(vertexCount);

    if (gVulkan.m_enablePerDrawVertexCounting)
        gVulkan.m_numVerticesDrawn += vertexCount;
}

void Device::DrawIndexed(uint vertexCount, uint startIndexLocation, uint baseVertexLocation)
{
    gVulkan.m_currCommandBuffer->DrawIndexed(vertexCount); // am i actually getting a vertex count or index count? (pretty sure it's an index count)
    
    if (gVulkan.m_enablePerDrawVertexCounting)
        gVulkan.m_numVerticesDrawn += vertexCount;
}
