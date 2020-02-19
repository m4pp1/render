#include "stdafx.h"
#include "Renderer/Camera/Inputs/FlyCameraInput.h"
#include "Renderer/DebugUtil/DebugText.h"

#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

FlyCameraInput::FlyCameraInput()
    : BaseCameraInput()
    , m_cameraPos(0, 0, -300)
    , m_cameraRot(0, 0, 0)
    , m_cameraLook(0, 0, 1)
    , m_cameraRight(1, 0, 0)
{
}

void FlyCameraInput::Init()
{
    m_cameraRot = DirectX::XMFLOAT3(0, 0, 0);
}

void FlyCameraInput::InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
{
    DirectX::XMFLOAT3 pos;
    pos.x = DirectX::XMVectorGetX(sceneCentre);
    pos.y = DirectX::XMVectorGetY(sceneCentre);
    pos.z = DirectX::XMVectorGetZ(sceneCentre) - (sceneRadius * 2.0f);

    // intended for TERRAIN_TEST, but they're probably okay globally

    m_cameraPos = pos;
}

void FlyCameraInput::UpdateCameraFromVars(Camera* camera)
{
    // extremely circuitous way of calculating 'up'. not a great vector class
    DirectX::XMFLOAT3 up;
    {
        DirectX::FXMVECTOR fxPos = DirectX::XMLoadFloat3(&m_cameraPos);
        DirectX::FXMVECTOR fxEye = DirectX::XMLoadFloat3(&m_cameraLook);

        DirectX::FXMVECTOR fxRight = DirectX::XMLoadFloat3(&m_cameraRight);
        DirectX::FXMVECTOR fxUp = DirectX::XMVector3Cross(fxEye, fxRight);

        DirectX::XMStoreFloat3(&up, fxUp);
    }

    DirectX::XMFLOAT3 eye(m_cameraPos);
    eye.x += m_cameraLook.x;
    eye.y += m_cameraLook.y;
    eye.z += m_cameraLook.z;
    camera->LookAt(
        DirectX::XMLoadFloat3(&m_cameraPos),
        DirectX::XMLoadFloat3(&eye),
        DirectX::XMLoadFloat3(&up));
}

void FlyCameraInput::UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData)
{
    m_cameraRot.x += state.m_padLX * commonData.m_rotateSpeed * 1.5f;
    m_cameraRot.z -= state.m_padLY * commonData.m_rotateSpeed * 1.5f;

    m_cameraRot.z = std::min(m_cameraRot.z, 1.0f);
    m_cameraRot.z = std::max(m_cameraRot.z, -1.0f);

    m_cameraRot.z -= (Input::Held(VK_UP))    ? commonData.m_rotateSpeed * 0.5f : 0;
    m_cameraRot.z += (Input::Held(VK_DOWN))  ? commonData.m_rotateSpeed * 0.5f : 0;
    m_cameraRot.x -= (Input::Held(VK_LEFT))  ? commonData.m_rotateSpeed * 0.5f : 0;
    m_cameraRot.x += (Input::Held(VK_RIGHT)) ? commonData.m_rotateSpeed * 0.5f : 0;

    if (state.m_mouseButtons & Input::State::MouseButtonL)
    {
        m_cameraRot.x += commonData.m_rotateSpeed * state.m_mouseMoveX * 0.25f;
        m_cameraRot.z += commonData.m_rotateSpeed * state.m_mouseMoveY * 0.25f;
    }

    DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(m_cameraRot.z, m_cameraRot.x, 0);
    DirectX::XMStoreFloat3(&m_cameraLook, rot.r[2]);
    DirectX::XMStoreFloat3(&m_cameraRight, rot.r[0]);

    DirectX::XMFLOAT3 move;
    DirectX::XMFLOAT3 absMove;
    move.x = move.y = move.z = 0;
    absMove.x = absMove.y = absMove.z = 0;

    move.x += state.m_padRX * commonData.m_moveSpeed;
    move.z -= state.m_padRY * commonData.m_moveSpeed;

    move.z += (Input::Held('W')) ? commonData.m_moveSpeed : 0;
    move.z -= (Input::Held('S')) ? commonData.m_moveSpeed : 0;
    move.x -= (Input::Held('A')) ? commonData.m_moveSpeed : 0;
    move.x += (Input::Held('D')) ? commonData.m_moveSpeed : 0;
    move.y += (Input::Held('P')) ? commonData.m_moveSpeed : 0;
    move.y -= (Input::Held('L')) ? commonData.m_moveSpeed : 0;
    move.y -= (Input::Held('Q')) ? commonData.m_moveSpeed : 0;
    move.y += (Input::Held('E')) ? commonData.m_moveSpeed : 0;

    if (Input::Held(VK_SHIFT))
        move.x *= 2.0f, move.y *= 2.0f, move.z *= 4.0f;

    move.z += state.m_mouseWheel * commonData.m_moveSpeed;

    absMove.y -= state.m_padShoulder * commonData.m_moveSpeed;

    DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix());
    viewMatrix.r[3] = DirectX::g_XMIdentityR3;
    DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);

    moveWorld = DirectX::XMVectorAdd(moveWorld, DirectX::XMLoadFloat3(&m_cameraPos));
    moveWorld = DirectX::XMVectorAdd(moveWorld, DirectX::XMLoadFloat3(&absMove));
    DirectX::XMStoreFloat3(&m_cameraPos, moveWorld);
}

void FlyCameraInput::DebugRender(Device* device)
{
    char a[128];
    sprintf_s(a, "g_cameraPos: %.02f, %.02f, %.02f cameraRot: %.02f, %.02f, %.02f", m_cameraPos.x, m_cameraPos.y, m_cameraPos.z, m_cameraRot.x, m_cameraRot.y, m_cameraRot.z);
    DebugText::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}
