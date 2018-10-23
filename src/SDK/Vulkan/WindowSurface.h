#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class Instance;

class WindowSurface
{
public:
	WindowSurface(Instance* instance, HWND hWnd);
	~WindowSurface();

	VkSurfaceKHR Get() const { return m_vkWindowSurface; }
	HWND GetHWND() { return m_hWnd; }

private:
	Instance* m_instance;
	HWND m_hWnd;
	VkSurfaceKHR m_vkWindowSurface;
};
