#include "stdafx.h"
#include "Camera/CameraInput.h"

#include "System/Input.h"
#include "Camera/Camera.h"
#include "DebugUtil/Text.h"
#include "Device.h"

//#define DEFAULT_ORBIT_CAMERA

float CameraMoveSpeed = 0.05f;//1.0f;
float CameraRotateSpeed = ((float)M_PI * 2.0f) / 60.0f;
float MouseSpeedMultiplier = 0.1f;

class BaseCameraInput
{
public:
    BaseCameraInput() {}

    virtual void UpdateCameraFromVars(Camera* camera) = 0;
    virtual void UpdateVarsFromInputs(const Input::State& state, Camera* camera) = 0;
    virtual void DebugRender(Device* device) = 0;
};

class OrbitCameraInput : public BaseCameraInput
{
public:
    OrbitCameraInput()
        : BaseCameraInput()
        , m_cameraRot(0, 0, 0)
        , m_cameraZoom(0)
        , m_sceneRadius(0)
    {
    }

    void Init()
    {
        m_cameraRot = DirectX::XMFLOAT3(0, 0, 0);
        m_cameraZoom = 0;
        m_sceneRadius = 0;
    }

    void SetRot(const DirectX::XMFLOAT3& rot)
    {
        m_cameraRot = rot;
    }

    void SetZoom(const float zoom)
    {
        m_cameraZoom = zoom;
    }

    void InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
    {
        m_sceneCentre = sceneCentre;
        m_sceneRadius = sceneRadius;

        if (m_cameraZoom == 0)
            SetZoom(sceneRadius);
    }

    void UpdateCameraFromVars(Camera* camera)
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

    void UpdateVarsFromInputs(const Input::State& state, Camera* camera)
    {
        m_cameraRot.z += (Input::Pressed('w')) ? CameraRotateSpeed : 0;
        m_cameraRot.z -= (Input::Pressed('s')) ? CameraRotateSpeed : 0;
        m_cameraRot.x -= (Input::Pressed('a')) ? CameraRotateSpeed : 0;
        m_cameraRot.x += (Input::Pressed('d')) ? CameraRotateSpeed : 0;
        m_cameraZoom += (Input::Pressed('p')) ? CameraMoveSpeed : 0;
        m_cameraZoom -= (Input::Pressed('l')) ? CameraMoveSpeed : 0;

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
            m_cameraRot.x += mouseX * CameraRotateSpeed;
            m_cameraRot.z += mouseZ * CameraRotateSpeed;
        }
        else if (state.m_mouseButtons & Input::State::MouseButtonR)
        {
            move.x -= mouseX * CameraMoveSpeed;
            move.z -= mouseZ * CameraMoveSpeed;
        }
        m_cameraZoom -= state.m_mouseWheel * CameraMoveSpeed * MouseSpeedMultiplier;

        DirectX::XMMATRIX viewMatrix = DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix());
        viewMatrix.r[3] = DirectX::g_XMIdentityR3;
        const DirectX::XMVECTOR moveWorld = DirectX::XMVector4Transform(DirectX::XMLoadFloat3(&move), viewMatrix);
        m_sceneCentre = DirectX::XMVectorAdd(m_sceneCentre, moveWorld);
    }

    void DebugRender(Device* device)
    {
        char a[128];
        sprintf_s(a, "cameraRot: %.02f, %.02f, %.02f cameraZoom: %.02f (sceneRadius: %.02f)", m_cameraRot.x, m_cameraRot.y, m_cameraRot.z, m_cameraZoom, m_sceneRadius);
        Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
    }

private:
    DirectX::XMFLOAT3   m_cameraRot;
    float               m_cameraZoom;
    DirectX::XMVECTOR   m_sceneCentre;
    float               m_sceneRadius;
};

class FlyCameraInput : public BaseCameraInput
{
public:
    FlyCameraInput()
        : BaseCameraInput()
        , m_cameraPos(0, 0, -300)
        , m_cameraRot(0, 0, 0)
        , m_cameraLook(0, 0, 1)
        , m_cameraRight(1, 0, 0)
    {
    }

    void Init()
    {
        m_cameraRot = DirectX::XMFLOAT3(0, 0, 0);
    }

    void SetPos(const DirectX::XMFLOAT3& pos)
    {
        m_cameraPos = pos;
    }

    void InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
    {
        DirectX::XMFLOAT3 pos;
        pos.x = DirectX::XMVectorGetX(sceneCentre);
        pos.y = DirectX::XMVectorGetY(sceneCentre);
        pos.z = DirectX::XMVectorGetZ(sceneCentre) - (sceneRadius * 2.0f);

        // intended for TERRAIN_TEST, but they're probably okay globally

        m_cameraPos = pos;
    }

    void UpdateCameraFromVars(Camera* camera)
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

    void UpdateVarsFromInputs(const Input::State& state, Camera* camera)
    {
        m_cameraRot.x += state.m_padLX * CameraRotateSpeed * 1.5f;
        m_cameraRot.z -= state.m_padLY * CameraRotateSpeed * 1.5f;

        m_cameraRot.z = min(m_cameraRot.z, 1.0f);
        m_cameraRot.z = max(m_cameraRot.z, -1.0f);

        m_cameraRot.z -= (Input::Pressed(VK_UP)) ? CameraRotateSpeed * 0.5f : 0;
        m_cameraRot.z += (Input::Pressed(VK_DOWN)) ? CameraRotateSpeed * 0.5f : 0;
        m_cameraRot.x -= (Input::Pressed(VK_LEFT)) ? CameraRotateSpeed * 0.5f : 0;
        m_cameraRot.x += (Input::Pressed(VK_RIGHT)) ? CameraRotateSpeed * 0.5f : 0;

        DirectX::XMMATRIX rot = DirectX::XMMatrixRotationRollPitchYaw(m_cameraRot.z, m_cameraRot.x, 0);
        DirectX::XMStoreFloat3(&m_cameraLook, rot.r[2]);
        DirectX::XMStoreFloat3(&m_cameraRight, rot.r[0]);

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

        moveWorld = DirectX::XMVectorAdd(moveWorld, DirectX::XMLoadFloat3(&m_cameraPos));
        DirectX::XMStoreFloat3(&m_cameraPos, moveWorld);
    }

    void DebugRender(Device* device)
    {
        char a[128];
        sprintf_s(a, "g_cameraPos: %.02f, %.02f, %.02f cameraRot: %.02f, %.02f, %.02f", m_cameraPos.x, m_cameraPos.y, m_cameraPos.z, m_cameraRot.x, m_cameraRot.y, m_cameraRot.z);
        Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
    }

private:
    DirectX::XMFLOAT3   m_cameraPos;
    DirectX::XMFLOAT3   m_cameraRot;
    DirectX::XMFLOAT3   m_cameraLook;
    DirectX::XMFLOAT3   m_cameraRight;
};

OrbitCameraInput    g_orbitCameraInput;
FlyCameraInput      g_flyCameraInput;
BaseCameraInput*    g_activeCameraInput = NULL;

void CameraInput::Init()
{
    CameraMoveSpeed = 0.05f;//1.0f;
    CameraRotateSpeed = ((float)M_PI * 2.0f) / 60.0f;

    g_orbitCameraInput.Init();
    g_flyCameraInput.Init();

    #ifdef DEFAULT_ORBIT_CAMERA
    g_activeCameraInput = &g_orbitCameraInput;
    #else
    g_activeCameraInput = &g_flyCameraInput;
    #endif
}

void CameraInput::SetRot(const DirectX::XMFLOAT3& rot)
{
    g_orbitCameraInput.SetRot(rot);
}

void CameraInput::SetZoom(const float zoom)
{
    g_orbitCameraInput.SetZoom(zoom);
}

void CameraInput::InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius)
{
    g_orbitCameraInput.InitForScene(sceneCentre, sceneRadius);
    g_flyCameraInput.InitForScene(sceneCentre, sceneRadius);
}

void CameraInput::SetupForTerrain()
{
    CameraRotateSpeed *= 0.25f;
    CameraMoveSpeed *= 0.25f;
}

void CameraInput::SetPos(const DirectX::XMFLOAT3& pos)
{
    g_flyCameraInput.SetPos(pos);
}

void CameraInput::Update(Device* device, Camera* camera, float dt)
{
    const Input::State& state = Input::GetState();

    // update camera (needs to be done before first update phase below. not ideal)
    g_activeCameraInput->UpdateCameraFromVars(camera);

    // set camera to device
    device->SetCamera(camera);

    // handle toggle
    if (Input::Pressed(' '))
    {
        if (g_activeCameraInput == &g_orbitCameraInput)
            g_activeCameraInput = &g_flyCameraInput;
        else
            g_activeCameraInput = &g_orbitCameraInput;
    }

    // update camera for next frame
    g_activeCameraInput->UpdateVarsFromInputs(state, camera);
}

void CameraInput::DebugRender(Device* device)
{
    g_activeCameraInput->DebugRender(device);
}
