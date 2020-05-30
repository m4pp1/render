#include "stdafx.h"
#include "Renderer/Camera/Inputs/OrbitCameraInput.h"
#include "Renderer/DebugUtil/DebugText.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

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
    m_cameraZoom = 1.0f;
    m_sceneRadius = 0;
}

void OrbitCameraInput::InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
{
    m_sceneCentre = sceneCentre;
    m_sceneRadius = sceneRadius;

    //if (m_cameraZoom == 0)
    //    SetZoom(sceneRadius);
}

void OrbitCameraInput::UpdateCameraFromVars(Camera* camera)
{
    DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(m_cameraRot.z, m_cameraRot.x, 0);

    DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, -(m_sceneRadius + m_cameraZoom)));
    DirectX::XMVECTOR up = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0));

    pos = DirectX::XMVector4Transform(pos, rot);
    pos = DirectX::XMVectorAdd(pos, m_sceneCentre);
    up = DirectX::XMVector4Transform(up, rot);

    glm::vec3 glPos, glAt, glUp;
    DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&glPos, pos);
    DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&glAt, m_sceneCentre);
    DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&glUp, up);
    camera->LookAt(
        glPos,
        glAt,
        glUp);
}

void OrbitCameraInput::UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData)
{
    m_cameraRot.z += (Input::Held('W')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.z -= (Input::Held('S')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.x -= (Input::Held('A')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.x += (Input::Held('D')) ? commonData.m_rotateSpeed : 0;
    m_cameraZoom +=  (Input::Held('P')) ? commonData.m_moveSpeed : 0;
    m_cameraZoom -=  (Input::Held('L')) ? commonData.m_moveSpeed : 0;

    DirectX::XMFLOAT3 move;
    move.x = move.y = move.z = 0;
    move.z += (Input::Held(VK_UP))    ? commonData.m_moveSpeed : 0;
    move.z -= (Input::Held(VK_DOWN))  ? commonData.m_moveSpeed : 0;
    move.x -= (Input::Held(VK_LEFT))  ? commonData.m_moveSpeed : 0;
    move.x += (Input::Held(VK_RIGHT)) ? commonData.m_moveSpeed : 0;
    //sceneCentre = DirectX::XMVectorAdd(sceneCentre, DirectX::XMLoadFloat3(&move));

    float mouseX = (float)state.m_mouseMoveX * commonData.m_mouseSpeedMultiplier;
    float mouseY = (float)state.m_mouseMoveY * commonData.m_mouseSpeedMultiplier;
    //Log("%.02f %.02f\n", mouseX, mouseX);
    if (state.m_mouseButtons & Input::State::MouseButtonL)
    {
        m_cameraRot.x += mouseX * commonData.m_rotateSpeed;
        m_cameraRot.z += mouseY * commonData.m_rotateSpeed;
    }
    else if (state.m_mouseButtons & Input::State::MouseButtonR)
    {
        move.x -= mouseX * commonData.m_moveSpeed;
        move.y += mouseY * commonData.m_moveSpeed;
    }
    m_cameraZoom -= state.m_mouseWheel * commonData.m_moveSpeed * commonData.m_mouseSpeedMultiplier;
    m_cameraZoom = std::max(m_cameraZoom, commonData.m_moveSpeed);

    DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, (DirectX::XMMATRIX&)camera->GetViewMatrix());
    viewMatrix.r[3] = DirectX::g_XMIdentityR3;
    const DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);
    m_sceneCentre = DirectX::XMVectorAdd(m_sceneCentre, moveWorld);
}

void OrbitCameraInput::DebugRender(Device* device)
{
    char a[128];
    sprintf_s(a, "cameraRot: %.02f, %.02f, %.02f cameraZoom: %.02f (sceneRadius: %.02f)", m_cameraRot.x, m_cameraRot.y, m_cameraRot.z, m_cameraZoom, m_sceneRadius);
    DebugText::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}
