#include "stdafx.h"
#include "WindowSurface.h"
#include "Instance.h"

#ifdef _WINDOWS
#include <vulkan_win32.h>
#else
#include <vulkan/vulkan_android.h>
#endif

WindowSurface::WindowSurface()
    : m_instance(nullptr)
    , m_param(nullptr)
    , m_vkWindowSurface(nullptr)
{
}

void WindowSurface::Init(Instance* instance, TSetupParam param)
{
    m_instance = instance;
    m_param = param;

#ifdef _WINDOWS
    VkWin32SurfaceCreateInfoKHR createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    createInfo.hwnd = param;
    createInfo.hinstance = GetModuleHandle(NULL);

    VK_CHECK(vkCreateWin32SurfaceKHR(instance->Get(), &createInfo, nullptr, &m_vkWindowSurface));
#else
    VkAndroidSurfaceCreateInfoKHR createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    createInfo.window = param;
    // TODO: .flags?
    VK_CHECK( vkCreateAndroidSurfaceKHR(instance->Get(), &createInfo, nullptr, &m_vkWindowSurface));
#endif

}

void WindowSurface::Done()
{
    vkDestroySurfaceKHR(m_instance->Get(), m_vkWindowSurface, nullptr);
}
