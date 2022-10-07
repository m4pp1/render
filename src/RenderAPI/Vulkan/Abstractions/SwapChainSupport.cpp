#include "stdafx.h"
#include "SwapChainSupport.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"

#ifdef ANDROID
#include <android/native_window.h>
#endif

SwapChainSupport::SwapChainSupport(VkPhysicalDevice vkDevice, VkSurfaceKHR vkSurface)
{
    // capabilities
    VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vkDevice, vkSurface, &m_capabilities));

    // formats
    uint32_t formatCount;
    vkGetPhysicalDeviceSurfaceFormatsKHR(vkDevice, vkSurface, &formatCount, nullptr);

    if (formatCount != 0)
    {
        m_formats.resize(formatCount);
        vkGetPhysicalDeviceSurfaceFormatsKHR(vkDevice, vkSurface, &formatCount, m_formats.data());
    }

    // present modes
    uint32_t presentModeCount;
    vkGetPhysicalDeviceSurfacePresentModesKHR(vkDevice, vkSurface, &presentModeCount, nullptr);

    if (presentModeCount != 0)
    {
        m_presentModes.resize(presentModeCount);
        vkGetPhysicalDeviceSurfacePresentModesKHR(vkDevice, vkSurface, &presentModeCount, m_presentModes.data());
    }
}

VkSurfaceFormatKHR SwapChainSupport::FindBestFormat(const bool srgbPresent) const
{
    // best case: no preference
    if (m_formats.size() == 1 && m_formats[0].format == VK_FORMAT_UNDEFINED)
        return m_formats[0];

    // find preferred format
    for (const VkSurfaceFormatKHR& availableFormat : m_formats)
    {
        if (availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
        {
            if (srgbPresent)
            {
                switch (availableFormat.format)
                {
                case VK_FORMAT_B8G8R8A8_SRGB:
                case VK_FORMAT_R8G8B8A8_SRGB:
                    return availableFormat;
                default:
                    break;
                }
            }
            else
            {
                switch (availableFormat.format)
                {
                case VK_FORMAT_B8G8R8A8_UNORM:
                case VK_FORMAT_R8G8B8A8_UNORM:
                    return availableFormat;
                default:
                    break;
                }
            }
        }
    }

    return m_formats[0]; // bit weird?
}

VkPresentModeKHR SwapChainSupport::FindBestPresentMode() const
{
    // "Unfortunately some drivers currently don't properly support VK_PRESENT_MODE_FIFO_KHR, 
    //  so we should prefer VK_PRESENT_MODE_IMMEDIATE_KHR if VK_PRESENT_MODE_MAILBOX_KHR is not available"
    // seems weird imo, VK_PRESENT_MODE_IMMEDIATE_KHR has tearing
    VkPresentModeKHR bestMode = VK_PRESENT_MODE_FIFO_KHR;

#ifdef DEBUG_DISABLE_FPS_CAP
    // disable fps cap, ie. run full speed
    for (const VkPresentModeKHR& availablePresentMode : m_presentModes)
    {
        if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR)
        {
            // favour tripple buffering
            return availablePresentMode;
        }
        else if (availablePresentMode == VK_PRESENT_MODE_IMMEDIATE_KHR)
        {
            // fall back to VK_PRESENT_MODE_IMMEDIATE_KHR if available
            bestMode = availablePresentMode;
        }
    }
#else
    // enable fps cap (ie. use VK_PRESENT_MODE_FIFO_KHR) which caps us to 60hz
    // https://github.com/KhronosGroup/Vulkan-Samples/blob/f12427dcf59b71fec030fe890423349db83a8c24/samples/performance/swapchain_images/README.md
#endif

    return bestMode;
}

VkExtent2D SwapChainSupport::ChooseSwapExtent(WindowSurface::TSetupParam param) const
{
    if (m_capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
    {
        // TODO: this is returning 640x500, something is amiss
        return m_capabilities.currentExtent;
    }

#ifdef _WINDOWS
    RECT rect;
    GetClientRect(param, &rect);

    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;

    VkExtent2D actualExtent = { /*DisplayW, DisplayH*/ (uint32_t)width, (uint32_t)height };
#else
    VkExtent2D actualExtent;
    actualExtent.width = ANativeWindow_getWidth(param);
    actualExtent.height = ANativeWindow_getHeight(param);
#endif

    actualExtent.width  = std::max(m_capabilities.minImageExtent.width,  std::min(m_capabilities.maxImageExtent.width,  actualExtent.width));
    actualExtent.height = std::max(m_capabilities.minImageExtent.height, std::min(m_capabilities.maxImageExtent.height, actualExtent.height));

    return actualExtent;
}

bool SwapChainSupport::ValidFormatsAndPresentModes() const
{
    return m_formats.size() && m_presentModes.size();
}
