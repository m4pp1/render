// construction moved to Init() so we can have static instance

#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class Instance;

class WindowSurface
{
public:
    WindowSurface();

#ifdef _WINDOWS
    typedef HWND TSetupParam;
#else
    typedef struct ANativeWindow* TSetupParam;
#endif

    void Init(Instance* instance, TSetupParam param);
    void Done();

    VkSurfaceKHR Get() const { assert(m_vkWindowSurface); return m_vkWindowSurface; }
    TSetupParam GetSetupParam() { assert(m_param); return m_param; }

private:
    Instance* m_instance;
    TSetupParam m_param;
    VkSurfaceKHR m_vkWindowSurface;
};
