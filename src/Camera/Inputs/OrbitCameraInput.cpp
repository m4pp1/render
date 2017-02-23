#include "stdafx.h"
#include "Camera/Inputs/OrbitCameraInput.h"

#include "Camera/Camera.h"
#include "DebugUtil/Text.h"
#include "Device.h"

OrbitCameraInput::OrbitCameraInput()
    : BaseCameraInput()
    , m_cameraRot(0, 0, 0)
    , m_cameraZoom(0)
    , m_sceneRadius(0)
{
}

void OrbitCameraInput::Init()
{
    m_cameraRot = DirectX::XMFLOAT3(0, 0, 0);
    m_cameraZoom = 0;
    m_sceneRadius = 0;
}

void OrbitCameraInput::InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
{
    m_sceneCentre = sceneCentre;
    m_sceneRadius = sceneRadius;

    if (m_cameraZoom == 0)
        SetZoom(sceneRadius);
}

void OrbitCameraInput::UpdateCameraFromVars(Camera* camera)
{
    DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(m_cameraRot.z, m_cameraRot.x, 0);

    DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, -(m_sceneRadius + m_cameraZoom)));
    DirectX::XMVECTOR up = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0));

    pos = DirectX::XMVector4Transform(pos, rot);
    up = DirectX::XMVector4Transform(up, rot);

    camera->LookAt(
        DirectX::XMVectorAdd(pos, m_sceneCentre),
        m_sceneCentre,
        up);
}

void OrbitCameraInput::UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData)
{
    m_cameraRot.z += (Input::Pressed('w')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.z -= (Input::Pressed('s')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.x -= (Input::Pressed('a')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.x += (Input::Pressed('d')) ? commonData.m_rotateSpeed : 0;
    m_cameraZoom += (Input::Pressed('p')) ? commonData.m_moveSpeed : 0;
    m_cameraZoom -= (Input::Pressed('l')) ? commonData.m_moveSpeed : 0;

    DirectX::XMFLOAT3 move;
    move.x = move.y = move.z = 0;
    move.z += (Input::Pressed(VK_UP))    ? commonData.m_moveSpeed : 0;
    move.z -= (Input::Pressed(VK_DOWN))  ? commonData.m_moveSpeed : 0;
    move.x -= (Input::Pressed(VK_LEFT))  ? commonData.m_moveSpeed : 0;
    move.x += (Input::Pressed(VK_RIGHT)) ? commonData.m_moveSpeed : 0;
    //sceneCentre = DirectX::XMVectorAdd(sceneCentre, DirectX::XMLoadFloat3(&move));

    float mouseX = (float)state.m_mouseMoveX * commonData.m_mouseSpeedMultiplier;
    float mouseZ = (float)state.m_mouseMoveY * commonData.m_mouseSpeedMultiplier;
    //Log("%.02f %.02f\n", mouseX, mouseX);
    if (state.m_mouseButtons & Input::State::MouseButtonL)
    {
        m_cameraRot.x += mouseX * commonData.m_rotateSpeed;
        m_cameraRot.z += mouseZ * commonData.m_rotateSpeed;
    }
    else if (state.m_mouseButtons & Input::State::MouseButtonR)
    {
        move.x -= mouseX * commonData.m_moveSpeed;
        move.z -= mouseZ * commonData.m_moveSpeed;
    }
    m_cameraZoom -= state.m_mouseWheel * commonData.m_moveSpeed * commonData.m_mouseSpeedMultiplier;

    DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix());
    viewMatrix.r[3] = DirectX::g_XMIdentityR3;
    const DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);
    m_sceneCentre = DirectX::XMVectorAdd(m_sceneCentre, moveWorld);
}

void OrbitCameraInput::DebugRender(Device* device)
{
    char a[128];
    sprintf_s(a, "cameraRot: %.02f, %.02f, %.02f cameraZoom: %.02f (sceneRadius: %.02f)", m_cameraRot.x, m_cameraRot.y, m_cameraRot.z, m_cameraZoom, m_sceneRadius);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}
