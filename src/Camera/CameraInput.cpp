#include "stdafx.h"
#include "Camera/CameraInput.h"

#include "System/Input.h"
#include "Camera/Camera.h"
#include "DebugUtil/Text.h"
#include "Device.h"

//#define ORBIT_CAMERA

float CameraMoveSpeed = 0.05f;//1.0f;
float CameraRotateSpeed = ((float)M_PI * 2.0f) / 60.0f;
float MouseSpeedMultiplier = 0.1f;

#ifdef ORBIT_CAMERA
DirectX::XMFLOAT3   g_cameraRot(0, 0, 0);
float               g_cameraZoom = 0;

DirectX::XMVECTOR   g_sceneCentre;
float               g_sceneRadius = 0;
#else
DirectX::XMFLOAT3   g_cameraPos(0, 0, -300);
DirectX::XMFLOAT3   g_cameraRot(0, 0, 0);
DirectX::XMFLOAT3   g_cameraLook(0, 0, 1);
DirectX::XMFLOAT3   g_cameraRight(1, 0, 0);
#endif

void CameraInput::Init()
{
    g_cameraRot = DirectX::XMFLOAT3(0, 0, 0);

#ifdef ORBIT_CAMERA
    g_cameraZoom = 0;
    g_sceneRadius = 0;
#endif
}

void CameraInput::SetRot(const DirectX::XMFLOAT3& rot)
{
#ifdef ORBIT_CAMERA
    g_cameraRot = rot;
#endif
}

void CameraInput::SetZoom(const float zoom)
{
#ifdef ORBIT_CAMERA
    g_cameraZoom = zoom;
#endif
}

float CameraInput::GetZoom()
{
#ifdef ORBIT_CAMERA
    return g_cameraZoom;
#else
    return 0;
#endif
}

void CameraInput::InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
{
#ifdef ORBIT_CAMERA
    g_sceneCentre = sceneCentre;
    g_sceneRadius = sceneRadius;

    if (CameraInput::GetZoom() == 0)
        CameraInput::SetZoom(sceneRadius);
#else
    DirectX::XMFLOAT3 pos;
    pos.x = DirectX::XMVectorGetX(sceneCentre);
    pos.y = DirectX::XMVectorGetY(sceneCentre);
    pos.z = DirectX::XMVectorGetZ(sceneCentre) - (sceneRadius * 2.0f);

    // intended for TERRAIN_TEST, but they're probably okay globally

    g_cameraPos = pos;
#endif
}

void CameraInput::SetupForTerrain()
{
    CameraRotateSpeed *= 0.25f;
    CameraMoveSpeed *= 0.25f;
}

void CameraInput::SetPos(const DirectX::XMFLOAT3& pos)
{
#ifdef ORBIT_CAMERA
#else
    g_cameraPos = pos;
#endif
}

void CameraInput::Update(Device* device, Camera* camera, float dt)
{
    const Input::State& state = Input::GetState();

    // update camera (needs to be done before first update phase below. not ideal)

#ifdef ORBIT_CAMERA
    DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(g_cameraRot.z, g_cameraRot.x, 0);

    DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, -(g_sceneRadius + g_cameraZoom)));
    DirectX::XMVECTOR up = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0));

    pos = DirectX::XMVector4Transform(pos, rot);
    up = DirectX::XMVector4Transform(up, rot);

    camera->LookAt(
        DirectX::XMVectorAdd(pos, g_sceneCentre),
        g_sceneCentre,
        up);

#else
    // extremely circuitous way of calculating 'up'. not a great vector class
    DirectX::XMFLOAT3 up;
    {
        DirectX::FXMVECTOR fxPos = DirectX::XMLoadFloat3(&g_cameraPos);
        DirectX::FXMVECTOR fxEye = DirectX::XMLoadFloat3(&g_cameraLook);

        DirectX::FXMVECTOR fxRight = DirectX::XMLoadFloat3(&g_cameraRight);
        DirectX::FXMVECTOR fxUp = DirectX::XMVector3Cross(fxEye, fxRight);

        DirectX::XMStoreFloat3(&up, fxUp);
    }

    DirectX::XMFLOAT3 eye(g_cameraPos);
    eye.x += g_cameraLook.x;
    eye.y += g_cameraLook.y;
    eye.z += g_cameraLook.z;
    camera->LookAt(
        DirectX::XMLoadFloat3(&g_cameraPos),
        DirectX::XMLoadFloat3(&eye),
        DirectX::XMLoadFloat3(&up));
#endif

    // set camera to device

    device->SetCamera(camera);

    // update camera for next frame

#ifdef ORBIT_CAMERA
    g_cameraRot.z += (Input::Pressed('w')) ? CameraRotateSpeed : 0;
    g_cameraRot.z -= (Input::Pressed('s')) ? CameraRotateSpeed : 0;
    g_cameraRot.x -= (Input::Pressed('a')) ? CameraRotateSpeed : 0;
    g_cameraRot.x += (Input::Pressed('d')) ? CameraRotateSpeed : 0;
    g_cameraZoom += (Input::Pressed('p')) ? CameraMoveSpeed : 0;
    g_cameraZoom -= (Input::Pressed('l')) ? CameraMoveSpeed : 0;

    DirectX::XMFLOAT3 move;
    move.x = move.y = move.z = 0;
    move.z += (Input::Pressed(VK_UP)) ? CameraMoveSpeed : 0;
    move.z -= (Input::Pressed(VK_DOWN)) ? CameraMoveSpeed : 0;
    move.x -= (Input::Pressed(VK_LEFT)) ? CameraMoveSpeed : 0;
    move.x += (Input::Pressed(VK_RIGHT)) ? CameraMoveSpeed : 0;
    //sceneCentre = DirectX::XMVectorAdd(sceneCentre, DirectX::XMLoadFloat3(&move));

    float mouseX = (float)state.m_mouseMoveX * MouseSpeedMultiplier;
    float mouseZ = (float)state.m_mouseMoveY * MouseSpeedMultiplier;
    //Log("%.02f %.02f\n", mouseX, mouseX);
    if (state.m_mouseButtons & Input::State::MouseButtonL)
    {
        g_cameraRot.x += mouseX * CameraRotateSpeed;
        g_cameraRot.z += mouseZ * CameraRotateSpeed;
    }
    else if (state.m_mouseButtons & Input::State::MouseButtonR)
    {
        move.x -= mouseX * CameraMoveSpeed;
        move.z -= mouseZ * CameraMoveSpeed;
    }
    g_cameraZoom -= state.m_mouseWheel * CameraMoveSpeed * MouseSpeedMultiplier;

    DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix());
    viewMatrix.r[3] = DirectX::g_XMIdentityR3;
    const DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);
    g_sceneCentre = DirectX::XMVectorAdd(g_sceneCentre, moveWorld);

#else
    g_cameraRot.x += state.m_padLX * CameraRotateSpeed * 1.5f;
    g_cameraRot.z -= state.m_padLY * CameraRotateSpeed * 1.5f;

    g_cameraRot.z = min(g_cameraRot.z, 1.0f);
    g_cameraRot.z = max(g_cameraRot.z, -1.0f);

    g_cameraRot.z -= (Input::Pressed(VK_UP)) ? CameraRotateSpeed * 0.5f : 0;
    g_cameraRot.z += (Input::Pressed(VK_DOWN)) ? CameraRotateSpeed * 0.5f : 0;
    g_cameraRot.x -= (Input::Pressed(VK_LEFT)) ? CameraRotateSpeed * 0.5f : 0;
    g_cameraRot.x += (Input::Pressed(VK_RIGHT)) ? CameraRotateSpeed * 0.5f : 0;

    DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(g_cameraRot.z, g_cameraRot.x, 0);
    DirectX::XMStoreFloat3(&g_cameraLook, rot.r[2]);
    DirectX::XMStoreFloat3(&g_cameraRight, rot.r[0]);

    DirectX::XMFLOAT3 move;
    move.x = move.y = move.z = 0;

    move.x += state.m_padRX * CameraMoveSpeed;
    move.z -= state.m_padRY * CameraMoveSpeed;

    move.z += (Input::Pressed('w')) ? CameraMoveSpeed : 0;
    move.z -= (Input::Pressed('s')) ? CameraMoveSpeed : 0;
    move.x -= (Input::Pressed('a')) ? CameraMoveSpeed : 0;
    move.x += (Input::Pressed('d')) ? CameraMoveSpeed : 0;
    move.y += (Input::Pressed('p')) ? CameraMoveSpeed : 0;
    move.y -= (Input::Pressed('l')) ? CameraMoveSpeed : 0;

    DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix());
    viewMatrix.r[3] = DirectX::g_XMIdentityR3;
    DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);

    moveWorld = DirectX::XMVectorAdd(moveWorld, DirectX::XMLoadFloat3(&g_cameraPos));
    DirectX::XMStoreFloat3(&g_cameraPos, moveWorld);
#endif
}

void CameraInput::DebugRender(Device* device)
{
#ifdef ORBIT_CAMERA
    char a[128];
    sprintf_s(a, "cameraRot: %.02f, %.02f, %.02f cameraZoom: %.02f (sceneRadius: %.02f)", g_cameraRot.x, g_cameraRot.y, g_cameraRot.z, g_cameraZoom, g_sceneRadius);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
#else
    char a[128];
    sprintf_s(a, "g_cameraPos: %.02f, %.02f, %.02f cameraRot: %.02f, %.02f, %.02f", g_cameraPos.x, g_cameraPos.y, g_cameraPos.z, g_cameraRot.x, g_cameraRot.y, g_cameraRot.z);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
#endif
}
