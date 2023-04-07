#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Vulkan/Derived/VulkanVertexLayout.h"
#ifdef _WINDOWS
#include "System/Windows/WindowsApplicationInitData.h"
#else
#include "System/Android/AndroidApplicationInitData.h" // clearly this will need fixing WINDOWS
#endif
#include "System/Log.h"
#include "RenderAPI/DeviceOptions.h"

Device::Device(const ApplicationInitData& initData, const LightingConfig& lightingConfig, ResourcesWrapper* resourcesWrapper)
    // common stuff
    : m_resourcesWrapper(resourcesWrapper)
    , m_width (initData.m_displayW)
    , m_height(initData.m_displayH)
    , m_lightingConfig(lightingConfig)
    //, m_mainDepthStencilTexture(NULL)
    //, m_annotation(NULL)
{
#ifdef _WINDOWS
    const WindowsApplicationInitData& winInitData = static_cast<const WindowsApplicationInitData&>(initData);
    WindowSurface::TSetupParam setupParam = winInitData.m_hWnd;
#else
    const AndroidApplicationInitData& winInitData = static_cast<const AndroidApplicationInitData&>(initData);
    WindowSurface::TSetupParam setupParam = winInitData.m_nativeWindow;
#endif

    assert(!sm_device);
    sm_device = this;

    InitCommon();

    LogicalDevice::SRGBFlags srgbFlags = { 0 };
#ifdef USE_SRGB
    srgbFlags.m_imageFormats = true;
#endif
#ifdef SRGB_PRESENT
    srgbFlags.m_present = true;
#endif

    gVulkan.g_device = this;
    gVulkan.Init(setupParam, srgbFlags);

    // things which can't happen until both gVulkan.Init() and InitCommon() have run
    gVulkan.PostInit();

    /*
    m_defaultViewVars.m_isClippingPass = false;
    m_defaultViewVars.m_deferredLighting = m_mainDeferredLighting;
    m_defaultViewVars.m_renderTargetTexture = NULL;
    //	m_defaultViewVars.m_depthStencilTexture = m_mainDepthStencilTexture;
    m_frameViewVars = &m_defaultViewVars; // startup fudge
    */
}

Device::~Device()
{
    gVulkan.Wait();

    assert(m_initables.size() == 0);

    gVulkan.EarlyDone();

    DoneCommon();

    gVulkan.Done();
    gVulkan.g_device = nullptr;

    assert(sm_device);
    sm_device = NULL;
}

//
//
//

struct MemStatsScope
{
    MemStatsScope(const char* text)
        : m_text(text)
    {
        gVulkan.GetMemStats(m_before);
    }
    ~MemStatsScope()
    {
        gVulkan.GetMemStats(m_after);

        Log("MemStats %s deltas device:%d staging:%d\n",
            m_text,
            m_after.m_used[HeapType_Device]  - m_before.m_used[HeapType_Device],
            m_after.m_used[HeapType_Staging] - m_before.m_used[HeapType_Staging]);
    }

    const char* m_text;
    MemStats m_before, m_after;
};


void Device::Attach()
{
    MemStatsScope stats("Attach");

    gVulkan.Attach();

    for (DeviceAttachable* attachable : m_attachables)
        attachable->Attach(this);
}

void Device::Detach()
{
    gVulkan.FlushDeferredDestroy(); // hack, so below result is more accurate

    MemStatsScope stats("Detach");

    for (DeviceAttachable* attachable : m_attachables)
        attachable->Detach(this);

    gVulkan.Detach();

    gVulkan.FlushDeferredDestroy(); // hack, so we see memory reclaimed immediately
}

//
//
//

bool Device::SupportsWireframe() const
{
    return gVulkan.m_logicalDevice.GetProperties().m_support.fillModeNonSolid;
}

bool Device::SupportsClipDistance() const
{
    return gVulkan.m_logicalDevice.GetProperties().m_support.m_shaderClipDistance;
}

//
//
//

void Device::WriteMarker(const char* text)
{
    gVulkan.WriteNextTimestamp(text);
}

void Device::PushDebugEvent(const char* text)
{
    gVulkan.MarkerBegin(text);

#ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.push_back(text);
#endif
}

void Device::PopDebugEvent()
{
    gVulkan.MarkerEnd();

#ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.pop_back();
#endif
}

//
// since this isn't necessarily availabe every frame, we'll just copy it directly from what Vulkan.cpp hass
//

void Device::PopulatePassTimings(PassTimingVector& passTimings) const
{
    passTimings = gVulkan.m_passTimings;
}

//
//
//

size_t Device::GetSwapChainLength() const
{
    return gVulkan.m_swapChain.GetNum();
}
