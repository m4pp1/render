#include "stdafx.h"
#include "Renderer/Camera/Inputs/OrbitCameraInput.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Maths/MiscGLM.h"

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
    m_cameraRot = glm::vec3(0, 0, 0);
    m_cameraZoom = 1.0f;
    m_sceneRadius = 0;
}

void OrbitCameraInput::InitForScene(glm::vec3 sceneCentre, float sceneRadius)
{
    m_sceneCentre = sceneCentre;
    m_sceneRadius = sceneRadius * 2.0f;

    //if (m_cameraZoom == 0)
    //    SetZoom(sceneRadius);
}

void OrbitCameraInput::UpdateCameraFromVars(Camera* camera)
{
    glm::matrix rot = glm::yawPitchRoll<float>(m_cameraRot.x, m_cameraRot.z, 0); // DirectX::XMMatrixRotationRollPitchYaw(m_cameraRot.z, m_cameraRot.x, 0);

#if 0
    glm::vec4 pos = glm::vec4(0, 0, -(m_sceneRadius + m_cameraZoom), 1);
    glm::vec4 up = glm::vec4(0, 1, 0, 1);

    pos = pos * rot;
    pos = pos + glm::vec4(m_sceneCentre.x, m_sceneCentre.y, m_sceneCentre.z, 0);
    up  = up * rot;
#else
    glm::vec3 pos = glm::vec3(0, 0, -(m_sceneRadius + m_cameraZoom));
    glm::vec3 up = glm::vec3(0, 1, 0);

    pos = glm::transform(pos, rot);
    pos = pos + m_sceneCentre;
    up = glm::transform(up, rot);
#endif

    camera->LookAt(
        pos,
        m_sceneCentre,
        up);

    m_cameraPos = pos;
}

void OrbitCameraInput::UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData)
{
    m_cameraRot.z += (Input::Held('W')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.z -= (Input::Held('S')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.x -= (Input::Held('A')) ? commonData.m_rotateSpeed : 0;
    m_cameraRot.x += (Input::Held('D')) ? commonData.m_rotateSpeed : 0;
    m_cameraZoom +=  (Input::Held('P')) ? commonData.m_moveSpeed : 0;
    m_cameraZoom -=  (Input::Held('L')) ? commonData.m_moveSpeed : 0;

    glm::vec4 move;
    move.x = move.y = move.z = move.w = 0;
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
    m_cameraZoom = std::max(m_cameraZoom, commonData.m_moveSpeed); // don't get too close

    glm::matrix viewMatrix = glm::inverse(camera->GetViewMatrix());
#ifdef GLM_NEW_FUNCS
    const glm::vec3 moveWorld = glm::transformNormal(move, viewMatrix);
    
    #ifdef GLM_NEW_FUNCS_VALIDATE// validation
    {
        glm::matrix_clear_translation(viewMatrix);
        const glm::vec3 moveWorld2 = glm::transform(move, viewMatrix);
        glm::AssertVectorsMatch(moveWorld, moveWorld2);
    }
    #endif
#else
    glm::matrix_clear_translation(viewMatrix);
    const glm::vec3 moveWorld = glm::transform(move, viewMatrix);
#endif
    m_sceneCentre += moveWorld;
}

void OrbitCameraInput::DebugRender(Device* device)
{
    char a[128];
    sprintf(a, "cameraRot: %.02f, %.02f, %.02f cameraZoom: %.02f (sceneRadius: %.02f cameraPos=%.02f,%.02f,%.02f)", m_cameraRot.x, m_cameraRot.y, m_cameraRot.z, m_cameraZoom, m_sceneRadius,
        m_cameraPos.x, m_cameraPos.y, m_cameraPos.z);
    DebugText::Queue2D(a, glm::vec3(-1.0f, -0.9f, 0), glm::vec4(1, 1, 1, 1));
}
