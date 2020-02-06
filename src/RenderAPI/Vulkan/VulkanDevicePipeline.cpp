#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanPipelineState.h"

#define USE_PIPELINE_CACHE // TODO: move this to shared code

extern PipelineStateVariantStack gGlobalPipelineVariantStack;

#ifdef USE_PIPELINE_CACHE
struct TCachedPipeline
{
    PipelineState*  m_state;
    uint32_t        m_refCount = 1;
};

typedef std::map<uint32_t, TCachedPipeline> TPipelineCache;
TPipelineCache g_pipelineCache;
uint32_t g_numCreatePipelineStateCalls = 0;
#endif

PipelineState* Device::CreatePipelineState(
    const ResourceName& resourceName,
    const PipelineStateSetup& pipelineStateSetup)
{
#ifdef USE_PIPELINE_CACHE
    g_numCreatePipelineStateCalls++;
    uint32_t pipelineHash = pipelineStateSetup.Hash();
    TPipelineCache::iterator iter = g_pipelineCache.find(pipelineHash);
    if (iter != g_pipelineCache.end())
    {
        TCachedPipeline& cached = iter->second;
        cached.m_refCount++;
        return cached.m_state;
    }
#endif

    PipelineState* pipelineState = new VulkanPipelineState(resourceName, pipelineStateSetup);
#ifdef USE_PIPELINE_CACHE
    TCachedPipeline cached;
    cached.m_state = pipelineState;
    g_pipelineCache[pipelineHash] = cached;
#endif
    return pipelineState;
}

void Device::DestroyPipelineState(PipelineState* pipelineState)
{
#ifdef USE_PIPELINE_CACHE
    for (TPipelineCache::iterator iter = g_pipelineCache.begin(); iter != g_pipelineCache.end(); ++iter)
    {
        TCachedPipeline& cached = iter->second;

        if (cached.m_state == pipelineState)
        {
            if (cached.m_refCount == 1)
            {
                // we are the only thing holding a pointer to the object, so delete it
                delete cached.m_state;

                // and remove it from the cache
                g_pipelineCache.erase(iter);
            }
            else
                cached.m_refCount--;

            return;
        }
    }
    assertm(false, "PipelineState not found in cache");
#endif
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    VulkanPipelineState* devicePipelineState = (VulkanPipelineState*)pipelineState;
    const VulkanPipelineStateVariantData* vulkanVariantData = devicePipelineState->Get(gVulkan.m_currRenderPass, gGlobalPipelineVariantStack);

    gVulkan.m_currCommandBuffer->BindPipeline(vulkanVariantData->m_vkPipeline);
    gVulkan.m_currPipeline = vulkanVariantData;
    gVulkan.m_currMaterial = nullptr; // sanity check, not strictly necessary
}
