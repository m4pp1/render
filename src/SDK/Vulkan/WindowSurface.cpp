#include "stdafx.h"
#include "WindowSurface.h"
#include "Instance.h"
#include <vulkan_win32.h>

WindowSurface::WindowSurface(Instance* instance, HWND hWnd)
	: m_instance(instance)
	, m_hWnd(hWnd)
{
	VkWin32SurfaceCreateInfoKHR createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
	createInfo.hwnd = hWnd;
	createInfo.hinstance = GetModuleHandle(NULL);

	VK_CHECK(vkCreateWin32SurfaceKHR(instance->Get(), &createInfo, nullptr, &m_vkWindowSurface));
}

WindowSurface::~WindowSurface()
{
	vkDestroySurfaceKHR(m_instance->Get(), m_vkWindowSurface, nullptr);
}
