// PhysicalDevices: enumerable prior to creatinging a LogicalDevice
// still useful after that point, primarily for caps (notably SwapChainSupport and vkGetPhysicalDeviceMemoryProperties)

// TODO: this file seems quite dependant

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#include "RenderAPI/DeviceOptions.h"

class Instance;

namespace PhysicalDevice
{
    VkPhysicalDevice Find(VkInstance vkInstance, VkSurfaceKHR vkSurface);
    uint32_t FindMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties);

    struct SwapChainSupport
    {
        VkSurfaceCapabilitiesKHR capabilities;
        std::vector<VkSurfaceFormatKHR> formats;
        std::vector<VkPresentModeKHR> presentModes;

        SwapChainSupport(VkPhysicalDevice vkDevice, VkSurfaceKHR vkSurface)
        {
            // capabilities
            VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vkDevice, vkSurface, &capabilities));

            // formats
            uint32_t formatCount;
            vkGetPhysicalDeviceSurfaceFormatsKHR(vkDevice, vkSurface, &formatCount, nullptr);

            if (formatCount != 0)
            {
                formats.resize(formatCount);
                vkGetPhysicalDeviceSurfaceFormatsKHR(vkDevice, vkSurface, &formatCount, formats.data());
            }

            // present modes
            uint32_t presentModeCount;
            vkGetPhysicalDeviceSurfacePresentModesKHR(vkDevice, vkSurface, &presentModeCount, nullptr);

            if (presentModeCount != 0)
            {
                presentModes.resize(presentModeCount);
                vkGetPhysicalDeviceSurfacePresentModesKHR(vkDevice, vkSurface, &presentModeCount, presentModes.data());
            }
        }

        VkSurfaceFormatKHR FindBestFormat()
        {
            // best case: no preference
            if (formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED)
                return formats[0];

            // find preferred format
            for (std::vector<VkSurfaceFormatKHR>::const_iterator iter = formats.begin(); iter != formats.end(); ++iter)
            {
                VkSurfaceFormatKHR availableFormat = *iter;

#ifdef SRGB_PRESENT
                if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
#else
                if (availableFormat.format == VK_FORMAT_B8G8R8A8_UNORM &&
#endif
                    availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
                {
                    return availableFormat;
                }
            }

            return formats[0];
        }

        VkPresentModeKHR FindBestPresentMode()
        {
            // "Unfortunately some drivers currently don't properly support VK_PRESENT_MODE_FIFO_KHR, 
            //  so we should prefer VK_PRESENT_MODE_IMMEDIATE_KHR if VK_PRESENT_MODE_MAILBOX_KHR is not available"
            // seems weird imo, VK_PRESENT_MODE_IMMEDIATE_KHR has tearing
            VkPresentModeKHR bestMode = VK_PRESENT_MODE_FIFO_KHR;

            for (std::vector<VkPresentModeKHR>::const_iterator iter = presentModes.begin(); iter != presentModes.end(); ++iter)
            {
                VkPresentModeKHR availablePresentMode = *iter;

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

            return bestMode;
        }

        VkExtent2D ChooseSwapExtent(HWND hWnd)
        {
            if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
            {
                // TODO: this is returning 640x500, something is amiss
                return capabilities.currentExtent;
            }

            RECT rect;
            GetClientRect(hWnd, &rect);

            int width = rect.right - rect.left;
            int height = rect.bottom - rect.top;

            VkExtent2D actualExtent = { /*DisplayW, DisplayH*/ (uint32_t)width, (uint32_t)height };

            actualExtent.width = std::max(capabilities.minImageExtent.width, std::min(capabilities.maxImageExtent.width, actualExtent.width));
            actualExtent.height = std::max(capabilities.minImageExtent.height, std::min(capabilities.maxImageExtent.height, actualExtent.height));

            return actualExtent;
        }
    };

}


