#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/DeviceLight.h"

void Device::SetLightingPixelConstantBuffer(const LightingPixelConstantBuffer& cbData)
{
    gVulkan.m_lightingGlobalUniformChain.Update(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, cbData);
}

void Device::SetSingleLightPushConstants(const Light& srcLight, const DirectX::XMMATRIX& sphereMatrix)
{
    Vulkan::PushConstants pushConstants;
    Vulkan::PushConstants::SingleLight& pc = pushConstants.m_singleLight;

    Camera* camera = GetCamera();

    ScissorRect viewportRect;
    GetViewportRect(viewportRect);

    ScissorRect scissorRect;
    pc.light.Init(srcLight, camera, viewportRect, scissorRect);
    pc.matrix = DirectX::XMMatrixTranspose(sphereMatrix * camera->GetViewMatrix());

    gVulkan.m_currCommandBuffer->PushConstants(gVulkan.m_globalPipelineLayout, Vulkan::PushConstantsStageMask, &pushConstants, sizeof(pushConstants));

    if (srcLight.m_isPoint)
        SetScissorRect(scissorRect);
    else
        SetScissorRect(viewportRect);
}
