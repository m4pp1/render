#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/DeviceLight.h"
#include "Maths/MiscGLM.h"

void Device::SetLightingPixelConstantBuffer(const LightingPixelConstantBuffer& cbData, const ShadowAttachData* shadowAttachData)
{
    int shadowConfigID = shadowAttachData ? shadowAttachData->m_shadowConfigID : 0;
    assert(shadowConfigID != -1);

    VulkanMultiSlotBuffer<DeviceMultiLightData>& lightingUniformChain = gVulkan.m_lightingGlobalUniformChain[shadowConfigID];
    DescriptorSetChain& lightingDescriptorSetChain = gVulkan.m_lightingDescriptorSetChain[shadowConfigID];

    // write data
    lightingUniformChain.Update(&gVulkan.m_logicalDevice, cbData);

    // write descriptor set
    std::array<const DescriptorSetChain*, 1> chains;
    chains[0] = &lightingDescriptorSetChain;

    std::array<uint32_t, 1> dynamicOffsets;
    dynamicOffsets[0] = (uint32_t)lightingUniformChain.GetOffset();

    gVulkan.CMD_BindDescriptorSetsToCurrentPipeline("lights", Vulkan::DescriptorSet_Lighting, chains.data(), chains.size(), dynamicOffsets.data(), dynamicOffsets.size());
}

// TODO_SINGLE_LIGHT: remove all this
bool Device::SupportsSingleLightPushConstants()
{
    return false;
    //return gVulkan.m_supportsSingleLightPushConstants;
}

void Device::SetSingleLightPushConstants(const Light& srcLight, const glm::matrix& sphereMatrix)
{
    //Vulkan::PushConstants pushConstants;
    //Vulkan::PushConstants::SingleLight& pc = pushConstants.m_singleLight;
    //
    //Camera* camera = GetCamera();
    //
    //ScissorRect viewportRect;
    //GetViewportRect(viewportRect);
    //
    //ScissorRect scissorRect;
    //pc.light.Init(srcLight, camera, viewportRect, scissorRect);
    //pc.matrix = glm::transpose(glm::mul(sphereMatrix,camera->GetViewMatrix()));
    //
    //gVulkan.CMD_SetPushConstants(pushConstants);
    //
    //if (srcLight.m_isPoint)
    //    SetScissorRect(scissorRect);
    //else
    //    SetScissorRect(viewportRect);
}

// currently these are only used by lighting, so it's clearer if they are here
void Device::GetViewportRect(struct ScissorRect& viewportRect) const
{
    VkRect2D& curr = gVulkan.m_currPassViewport;

    viewportRect.left = curr.offset.x;
    viewportRect.top = curr.offset.y;
    viewportRect.right = curr.extent.width - 1; // need to check, but i think this is how dx works
    viewportRect.bottom = curr.extent.height - 1;
}

void Device::SetScissorRect(ScissorRect& scissorRect)
{
    gVulkan.m_currCommandBuffer->SetScissor(
        scissorRect.left,
        scissorRect.top,
        scissorRect.GetWidth(),
        scissorRect.GetHeight());
}

void Device::Shadow_Attach(Texture* shadowTexture, const TextureSamplerSetup& samplerSetup, ShadowAttachData& outShadowAttachData)
{
    VulkanTexture* vulkanTexture = (VulkanTexture*)shadowTexture;
    gVulkan.Shadow_Attach(vulkanTexture, samplerSetup, outShadowAttachData);
}

void Device::Shadow_Detach(ShadowAttachData& shadowAttachData)
{
    gVulkan.Shadow_Detach(shadowAttachData);
}
