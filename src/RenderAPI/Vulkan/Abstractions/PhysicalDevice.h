// PhysicalDevices: enumerable prior to creatinging a LogicalDevice
// still useful after that point, primarily for caps (notably SwapChainSupport and vkGetPhysicalDeviceMemoryProperties)

// TODO: this file seems quite dependant

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"
#ifdef ANDROID
// TODO: fix DeviceOptions.h SRGB dependency
#else
#include "RenderAPI/DeviceOptions.h"
#endif

#ifdef ANDROID
#include <android/native_window.h>
#endif

class Instance;

namespace PhysicalDevice
{
    VkPhysicalDevice Find(VkInstance vkInstance, VkSurfaceKHR vkSurface);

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

                if (availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
                {
                    switch(availableFormat.format)
                    {
#ifdef SRGB_PRESENT
                        case VK_FORMAT_B8G8R8A8_SRGB:
                        case VK_FORMAT_R8G8B8A8_SRGB:
#else
                        case VK_FORMAT_B8G8R8A8_UNORM:
                        case VK_FORMAT_R8G8B8A8_UNORM:
#endif
                            return availableFormat;
                        default:
                            break;

                    }
                }
            }

            return formats[0]; // bit weird?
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

#ifdef _WINDOWS
        VkExtent2D ChooseSwapExtent(HWND hWnd)
#else
        VkExtent2D ChooseSwapExtent(ANativeWindow* nativeWindow)
#endif
        {
            if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
            {
                // TODO: this is returning 640x500, something is amiss
                return capabilities.currentExtent;
            }

#ifdef _WINDOWS
            RECT rect;
            GetClientRect(hWnd, &rect);

            int width = rect.right - rect.left;
            int height = rect.bottom - rect.top;

            VkExtent2D actualExtent = { /*DisplayW, DisplayH*/ (uint32_t)width, (uint32_t)height };
#else
            VkExtent2D actualExtent;
            actualExtent.width = ANativeWindow_getWidth(nativeWindow);
            actualExtent.height = ANativeWindow_getHeight(nativeWindow);
#endif

            actualExtent.width = std::max(capabilities.minImageExtent.width, std::min(capabilities.maxImageExtent.width, actualExtent.width));
            actualExtent.height = std::max(capabilities.minImageExtent.height, std::min(capabilities.maxImageExtent.height, actualExtent.height));

            return actualExtent;
        }
    };

    struct Properties
    {
        void GatherFromDeviceQuery(VkPhysicalDevice vkPhysicalDevice);
        void SetDeviceFeatures(VkPhysicalDeviceFeatures& features);

        struct Support
        {
            bool m_shaderClipDistance;      // for Landscape
            bool m_textureCompressionBC;    // for Alex (and likely Landscape)
            bool fillModeNonSolid;          // for debug
        } m_support;
        size_t m_uniformBufferAlignment;
    };
}


