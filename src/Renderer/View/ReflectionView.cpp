#include "stdafx.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/Scene/SceneFlags.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

ReflectionView* g_ReflectionView;

ReflectionView::ReflectionView(Device* device, const LightingConfig& lightingConfig)
{
    g_ReflectionView = this;

    m_sceneFlags |= SceneFlags_IsClippingPass;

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
    DirectX::XMVECTOR xDefaultEye = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&defaultCamera->GetEyePos());
    DirectX::XMFLOAT3 defaultEye;
    DirectX::XMStoreFloat3(&defaultEye, xDefaultEye);

    DirectX::XMVECTOR xDefaultAt = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&defaultCamera->GetAtPos());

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
    glm::vec3 glEye, glAt, glUp;
    DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&glEye, xNewEye);
    DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&glAt, xNewAbsoluteAt);
    DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&glUp, xUp);

    m_camera->LookAt(glEye, glAt, glUp);
}

void ReflectionView::Landscape_SetVars(float seaLevel, const DirectX::XMMATRIX& landscapeMatrix)
{
    g_ReflectionView->m_seaLevel = seaLevel;
    g_ReflectionView->m_landscapeMatrix = landscapeMatrix;
}

void ReflectionView::Water_GetReflectionMatrix(Device* device, DirectX::XMMATRIX& reflectionMatrix)
{
    reflectionMatrix = (DirectX::XMMATRIX&)device->BuildWorldViewProjectionMatrix(  // TODO: remove casts
        (glm::matrix&)g_ReflectionView->m_landscapeMatrix,
        g_ReflectionView->m_camera);
}
