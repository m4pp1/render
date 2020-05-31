#include "stdafx.h"
#include "Renderer/Camera/Inputs/FlyCameraInput.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Maths/MiscGLM.h"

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
    m_cameraRot = glm::vec3(0, 0, 0);
}

void FlyCameraInput::InitForScene(glm::vec3 sceneCentre, float sceneRadius)
{
    glm::vec3 pos;
    pos.x = sceneCentre.x;
    pos.y = sceneCentre.y;
    pos.z = sceneCentre.z - (sceneRadius * 2.0f);

    // intended for TERRAIN_TEST, but they're probably okay globally

    m_cameraPos = pos;
}

void FlyCameraInput::UpdateCameraFromVars(Camera* camera)
{
    // extremely circuitous way of calculating 'up'. not a great vector class
    glm::vec3 up;
    {
        glm::vec3 fxPos = m_cameraPos;
        glm::vec3 fxEye = m_cameraLook;

        glm::vec3 fxRight = m_cameraRight;
        glm::vec3 fxUp = glm::cross(fxEye, fxRight);

        up = fxUp;
    }

    glm::vec3 eye(m_cameraPos);
    eye.x += m_cameraLook.x;
    eye.y += m_cameraLook.y;
    eye.z += m_cameraLook.z;
    camera->LookAt(
        m_cameraPos,
        eye,
        up);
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

    // yawPitchRoll
    glm::matrix rot = glm::yawPitchRoll<float>(m_cameraRot.x, m_cameraRot.z, 0); // DirectX::XMMatrixRotationRollPitchYaw(m_cameraRot.z, m_cameraRot.x, 0);
    m_cameraLook  = rot[2];
    m_cameraRight = rot[0];

    glm::vec3 move;
    glm::vec3 absMove;
    move.x = move.y = move.z =  0;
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

    glm::matrix viewMatrix = /*glm::inverse*/(camera->GetViewMatrix());
    viewMatrix[3] = glm::zero<glm::vec4>();
    glm::vec3 moveWorld = glm::transform(move, viewMatrix);

    moveWorld += m_cameraPos;
    moveWorld += absMove;
    m_cameraPos = moveWorld;
}

void FlyCameraInput::DebugRender(Device* device)
{
    char a[128];
    sprintf_s(a, "g_cameraPos: %.02f, %.02f, %.02f cameraRot: %.02f, %.02f, %.02f", m_cameraPos.x, m_cameraPos.y, m_cameraPos.z, m_cameraRot.x, m_cameraRot.y, m_cameraRot.z);
    DebugText::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -0.95f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
    //DebugText::Render2D(a, glm::vec3(-1.0f, -0.95f, 0), glm::vec4(1, 1, 1, 1));
}
