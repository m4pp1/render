// construction moved to Init() so we can have static instance

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class Instance;

class WindowSurface
{
public:
    WindowSurface();

    void Init(Instance* instance, HWND hWnd);
    void Done();

    VkSurfaceKHR Get() const { assert(m_vkWindowSurface); return m_vkWindowSurface; }
    HWND GetHWND() { assert(m_hWnd); return m_hWnd; }

private:
    Instance* m_instance;
    HWND m_hWnd;
    VkSurfaceKHR m_vkWindowSurface;
};
