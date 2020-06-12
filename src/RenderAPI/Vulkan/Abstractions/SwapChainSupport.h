#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "WindowSurface.h" // for WindowSurface::TSetupParam, which tbh we could move out

class SwapChainSupport
{
public:
    SwapChainSupport(VkPhysicalDevice vkDevice, VkSurfaceKHR vkSurface);

    VkSurfaceFormatKHR FindBestFormat(const bool srgbPresent) const;
    VkPresentModeKHR FindBestPresentMode() const;
    VkExtent2D ChooseSwapExtent(WindowSurface::TSetupParam param) const;

    const VkSurfaceCapabilitiesKHR& GetCapabilities() const { return m_capabilities; }
    bool ValidFormatsAndPresentModes() const;

private:
    VkSurfaceCapabilitiesKHR        m_capabilities;
    std::vector<VkSurfaceFormatKHR> m_formats;
    std::vector<VkPresentModeKHR>   m_presentModes;
};
