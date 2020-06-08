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
    const glm::vec3& defaultEye = defaultCamera->GetEyePos();
    const glm::vec3& defaultAt = defaultCamera->GetAtPos();

    // calculate new 'pos'
    glm::vec3 newEye = defaultEye;
    newEye.y = -newEye.y + (m_seaLevel * 2.0f);

    // calculate new 'at' (y flip of old 'at')
    glm::vec3 oldRelativeAt = defaultAt - defaultEye;
    oldRelativeAt = oldRelativeAt * glm::vec3(1, -1, 1);
    glm::vec3 newAbsoluteAt = newEye + oldRelativeAt;

    // calculate new 'up'
    glm::vec3 up = glm::vec3(0, 1, 0);

    // update camera
    m_camera->LookAt(newEye, newAbsoluteAt, up);
}

void ReflectionView::Landscape_SetVars(float seaLevel, const glm::matrix& landscapeMatrix)
{
    g_ReflectionView->m_seaLevel = seaLevel;
    g_ReflectionView->m_landscapeMatrix = landscapeMatrix;
}

void ReflectionView::Water_GetReflectionMatrix(Device* device, glm::matrix &reflectionMatrix)
{
    reflectionMatrix = device->BuildWorldViewProjectionMatrix(
        g_ReflectionView->m_landscapeMatrix,
        g_ReflectionView->m_camera);
}
