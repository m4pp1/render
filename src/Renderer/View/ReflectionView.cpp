#include "stdafx.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/Feature/DeferredLighting.h"
#include "Renderer/Feature/PostProcess/AntiAlias.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Pass/RenderPass.h"

// we can save some memory bandwidth with U8 if we don't need HDR water
#if 1
int ReflectionView::RenderTargetFormat = DeviceRenderTargetFormat_ARGB_U8;
#else
int ReflectionView::RenderTargetFormat = DeviceRenderTargetFormat_ARGB_Float;
#endif

// setting to true also saves some bandwidth and blurs a little
const bool ReflectionDownscale = false; // if reflection is more visible, this is worth doing
const float ReflectionDownscaleFactor = 0.5f;

// will only used if ReflectionDownscale == false
const bool ReflectionBlur = false;//true; // MAT_TODO: disabled until FullScreenEffect usable

ReflectionView* g_ReflectionView;

ReflectionView::ReflectionView(Device* device, const LightingConfig& lightingConfig)
    : m_deferredLighting(NULL)
    , m_depthStencil(NULL)
    , m_blurRenderTarget(NULL)
{
    g_ReflectionView = this;

    m_viewVars.m_isClippingPass = true;

    // setup camera
    m_camera = new Camera();
    // clunky copy
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_aspect = device->GetAspect();
    m_camera->SetPerspectiveVars(cameraPerspectiveVars);

    // setup target etc
    int w = device->GetWidth();
    int h = device->GetHeight();

    // TODO: none of this is used
    if (ReflectionDownscale)
    {
        w = (int)((float)(w)* ReflectionDownscaleFactor);
        h = (int)((float)(h)* ReflectionDownscaleFactor);
    }

    if (ReflectionDownscale)
        m_deferredLighting = new DeferredLighting(device, lightingConfig, w, h);

    m_renderTarget = device->CreateRenderTarget(ResourceName("ReflectedTarget"), w, h, (DeviceRenderTargetFormat)RenderTargetFormat);

    if (ReflectionDownscale)
    {
        m_depthStencil = device->CreateDepthBuffer(ResourceName("ReflectedDS"), w, h);
    }
    else if (ReflectionBlur)
    {
        // nb. this will leak an extra set of Tweakables into PostProc
        m_blurRenderTarget = device->CreateRenderTarget(ResourceName("ReflectedBlurTarget"), w, h, (DeviceRenderTargetFormat)RenderTargetFormat);
        m_antiAlias = new AntiAlias(device, device->GetDeferredNormalsTexture(), "Landscape.Water.Reflect"); // weird name, but AA reuse like this not ideal
    }

    //RenderPassSetup pass;
    //m_renderPass = device->CreateRenderPass(ResourceName("Reflection Pass"), pass);
}

ReflectionView::~ReflectionView()
{
    //delete m_renderPass;

    delete m_antiAlias;
    
    if (m_blurRenderTarget)
        TextureManager::Free(m_blurRenderTarget);

    TextureManager::Free(m_renderTarget);
    delete m_camera;
    delete m_deferredLighting;

    g_ReflectionView = NULL;
}

// build a reflection matrix, which will replace the view matrix
// see http://www.rastertek.com/dx11tut27.html CameraClass::RenderReflection()
void ReflectionView::UpdateCameraFrom(Camera* defaultCamera)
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

    if (!ReflectionDownscale && ReflectionBlur)
        *reflectionTexture = g_ReflectionView->m_blurRenderTarget;
}

void ReflectionView::RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting)
{
    View::RenderBegin(device, scene, m_camera, viewLighting); // override camera
}

/*void ReflectionView::Render(Device* device, Camera* defaultCamera, Scene& scene, ScenePassCallback* callback, const ViewLighting& viewLighting)
{
    ScopedDebugEvent scope(device, "ReflectionView"); // preferable to calling SetName(), which would mean the 'AA' isn't wrapped

    //device->BeginPass(m_renderPass); // tbh, this is a bit at odds with ViewVars

    Device::ViewVars viewVars;

    viewVars.m_isClippingPass = true;
    viewVars.m_deferredLighting = m_deferredLighting;
    viewVars.m_renderTargetTexture = m_renderTarget;
    viewVars.m_depthStencilTexture = m_depthStencil;

    View::InternalRender(device, m_camera, scene, callback, viewLighting, &viewVars);

    if (!ReflectionDownscale && ReflectionBlur)
        m_antiAlias->Render(device, m_renderTarget, m_blurRenderTarget);

    //device->EndPass(m_renderPass);
}*/
