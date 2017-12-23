#include "stdafx.h"
#include "View/ReflectionView.h"
#include "Landscape/Landscape.h" // not good
#include "Feature/DeferredLighting.h"
#include "Device.h"
#include "Camera/Camera.h"
#include "Texture/Texture.h"

// we can save some memory bandwidth with U8 if we don't need HDR water
#if 1
int ReflectionView::RenderTargetFormat = Device::RenderTargetFormat_ARGB_U8;
#else
int ReflectionView::RenderTargetFormat = Device::RenderTargetFormat_ARGB_Float;
#endif

// also saves some bandwidth and blurs a little
const int ReflectionDownscale = 2;

ReflectionView* g_ReflectionView;

ReflectionView::ReflectionView(Device* device, const LightingConfig& lightingConfig)
    : m_deferredLighting(NULL)
    , m_depthStencil(NULL)
{
    g_ReflectionView = this;

    SetViewName("ReflectionView");

    // setup camera
    m_camera = new Camera();
    // clunky copy
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_aspect = device->GetAspect();
    m_camera->SetPerspectiveVars(cameraPerspectiveVars);

    // setup target etc
    int w = device->GetWidth() / ReflectionDownscale;
    int h = device->GetHeight() / ReflectionDownscale;

    if (ReflectionDownscale != 1)
        m_deferredLighting = new DeferredLighting(device, lightingConfig, w, h);

    m_renderTarget = device->CreateRenderTarget(ResourceName("ReflectedTarget"), w, h, (Device::RenderTargetFormat)RenderTargetFormat);

    if (ReflectionDownscale != 1)
        m_depthStencil = device->CreateDepthBuffer(ResourceName("ReflectedDS"), w, h);
}

ReflectionView::~ReflectionView()
{
    delete m_renderTarget;
    delete m_camera;
    delete m_deferredLighting;

    g_ReflectionView = NULL;
}

void ReflectionView::Landscape_SetVars(float seaLevel, const DirectX::XMMATRIX& landscapeMatrix)
{
    g_ReflectionView->m_seaLevel = seaLevel;
    g_ReflectionView->m_landscapeMatrix = landscapeMatrix;
}

void ReflectionView::Water_GetVars(DirectX::XMMATRIX& landscapeMatrix, Camera** cameraPtr, Texture** reflectionTexture)
{
    landscapeMatrix = g_ReflectionView->m_landscapeMatrix;
    *cameraPtr = g_ReflectionView->m_camera;
    *reflectionTexture = g_ReflectionView->m_renderTarget;
}

void ReflectionView::Render(Device* device, Camera* defaultCamera, Scene& scene, ViewLighting& viewLighting)
{
    UpdateCamera(defaultCamera);

    Device::ViewVars viewVars;

    viewVars.m_isClippingPass = true;
    viewVars.m_deferredLighting = m_deferredLighting;
    viewVars.m_renderTargetTexture = m_renderTarget;
    viewVars.m_depthStencilTexture = m_depthStencil;

    View::InternalRender(device, m_camera, scene, viewLighting, &viewVars);
}

// build a reflection matrix, which will replace the view matrix
// see http://www.rastertek.com/dx11tut27.html CameraClass::RenderReflection()
void ReflectionView::UpdateCamera(Camera* defaultCamera)
{
    // get positions from defaultCamera to DirectX::XMFLOAT3s
    DirectX::XMVECTOR xDefaultEye = defaultCamera->GetEyePos();
    DirectX::XMFLOAT3 defaultEye;
    DirectX::XMStoreFloat3(&defaultEye, xDefaultEye);

    DirectX::XMVECTOR xDefaultAt = defaultCamera->GetAtPos();

    // calculate new 'pos'
    DirectX::XMFLOAT3 newEye = defaultEye;
    newEye.y = -newEye.y + (m_seaLevel * 2.0f);

    DirectX::XMVECTOR xNewEye = DirectX::XMLoadFloat3(&newEye);

    // calculate new 'at' (y flip of old 'at')
    DirectX::XMVECTOR xOldRelativeAt = DirectX::XMVectorSubtract(xDefaultAt, xDefaultEye);
    xOldRelativeAt = DirectX::XMVectorMultiply(xOldRelativeAt, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(1, -1, 1)));
    DirectX::XMVECTOR xNewAbsoluteAt = DirectX::XMVectorAdd(DirectX::XMLoadFloat3(&newEye), xOldRelativeAt);

    // calculate new 'up'
    DirectX::XMVECTOR xUp = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0));

    // update camera
    m_camera->LookAt(xNewEye, xNewAbsoluteAt, xUp);
}
