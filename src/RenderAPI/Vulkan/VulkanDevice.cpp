#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Vulkan/Vulkan.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Vulkan/Derived/VulkanVertexLayout.h"

Device::Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig)
// common stuff
    : m_width(width)
    , m_height(height)
    , m_lightingConfig(lightingConfig)
    , m_activeCamera(NULL)
    //, m_mainDepthStencilTexture(NULL)
    //, m_annotation(NULL)
    , m_mainDeferredLighting(NULL)
    , m_frameViewVars(NULL)
    , m_debugWireframe(false)
{
    assert(!sm_device);
    sm_device = this;

    InitCommon();

    gVulkan.g_device = this;
    gVulkan.Init(hWnd);

    // things which can't happen until both gVulkan.Init() and InitCommon() have run
    gVulkan.PostInit();

    /*
    Locators::Init(this);
    Text::Init(this);
    Line::Init(this);
    Sphere::Init(this);

    m_defaultViewVars.m_isClippingPass = false;
    m_defaultViewVars.m_deferredLighting = m_mainDeferredLighting;
    m_defaultViewVars.m_renderTargetTexture = NULL;
    //	m_defaultViewVars.m_depthStencilTexture = m_mainDepthStencilTexture;
    m_frameViewVars = &m_defaultViewVars; // startup fudge
    */

    Text::Init(this); // TODO: move to common code
}

Device::~Device()
{
    gVulkan.Wait();

    Text::Done(); // TODO: move to common code

    DoneCommon();

    gVulkan.Done();
    gVulkan.g_device = nullptr;

    assert(sm_device);
    sm_device = NULL;
}

//
//
//

void Device::Attach()
{
    gVulkan.Attach();
}

void Device::Detach()
{
    gVulkan.Detach();
}

//
//
//

void Device::GetViewportRect(struct ScissorRect& viewportRect) const
{
    // TODO: this is not the proper viewport!!
    viewportRect.left = 0;
    viewportRect.top = 0;
    viewportRect.right = GetWidth() - 1; // need to check, but i think this is how dx works
    viewportRect.bottom = GetHeight() - 1;
}

void Device::SetScissorRect(ScissorRect& scissorRect)
{
    gVulkan.m_currCommandBuffer->SetScissor(
        scissorRect.left,
        scissorRect.top,
        scissorRect.GetWidth(),
        scissorRect.GetHeight());
}

//
//
//

VertexLayout* Device::CreateLayout(const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
{
    return new VulkanVertexLayout(setup);
}

//
//
//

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
//
//

size_t Device::GetSwapChainLength() const
{
    return gVulkan.m_swapChain.GetNum();
}
