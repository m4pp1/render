#include "stdafx.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/Feature/DeferredLighting.h"
#include "Renderer/Feature/PostProcess/AntiAlias.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Pass/RenderPass.h"

ReflectionView* g_ReflectionView;

ReflectionView::ReflectionView(Device* device, const LightingConfig& lightingConfig)
{
    g_ReflectionView = this;

    // setup camera
    m_camera = new Camera();
    // clunky copy
    Camera::PerspectiveVars cameraPerspectiveVars;
    cameraPerspectiveVars.m_aspect = device->GetAspect();
    m_camera->SetPerspectiveVars(cameraPerspectiveVars);
}

ReflectionView::~ReflectionView()
{
    delete m_camera;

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

void ReflectionView::Water_GetReflectionMatrix(Device* device, DirectX::XMMATRIX& reflectionMatrix)
{
    reflectionMatrix = device->BuildWorldViewProjectionMatrix(
        g_ReflectionView->m_landscapeMatrix,
        g_ReflectionView->m_camera);
}

void ReflectionView::RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const bool isDeferredView)
{
    View::RenderBegin(device, scene, m_camera, viewLighting, isDeferredView); // override camera
}
