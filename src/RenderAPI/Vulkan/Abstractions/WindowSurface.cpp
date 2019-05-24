#include "stdafx.h"
#include "WindowSurface.h"
#include "Instance.h"
#include <vulkan_win32.h>

WindowSurface::WindowSurface()
    : m_instance(nullptr)
    , m_hWnd(nullptr)
    , m_vkWindowSurface(nullptr)
{
}

void WindowSurface::Init(Instance* instance, HWND hWnd)
{
    m_instance = instance;
    m_hWnd = hWnd;

    VkWin32SurfaceCreateInfoKHR createInfo = {};
    createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    createInfo.hwnd = hWnd;
    createInfo.hinstance = GetModuleHandle(NULL);

    VK_CHECK(vkCreateWin32SurfaceKHR(instance->Get(), &createInfo, nullptr, &m_vkWindowSurface));
}

void WindowSurface::Done()
{
    vkDestroySurfaceKHR(m_instance->Get(), m_vkWindowSurface, nullptr);
}
