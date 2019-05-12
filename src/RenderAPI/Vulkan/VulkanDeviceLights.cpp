#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Light/DeviceLight.h"

void Device::SetLightingPixelConstantBuffer(const LightingPixelConstantBuffer& cbData)
{
    gVulkan.m_lightingGlobalUniformChain.Update(&gVulkan.m_logicalDevice, gVulkan.m_tempCommandBuffer, cbData);
}
