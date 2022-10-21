// very basics (for wrong dx): http://www.directxtutorial.com/Lesson.aspx?lessonid=9-4-5

#include "stdafx.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"
#include "Maths/MiscGLM.h"

Camera::Camera()
    : m_isFirstCall(true)
{
    m_eyePos = glm::vec3(0, 0, -1); // note: used to use .w=1
    LookAt(
        glm::vec3(0, 0,-1),
        glm::vec3(0, 0, 0),
        glm::vec3(0, 1, 0));

    SetPerspectiveVars(PerspectiveVars());
}

void Camera::LookAt(const glm::vec3& eye, const glm::vec3& at, const glm::vec3& up)
{
    m_eyePos = eye;
    m_atPos = at;
    m_lookAtUp = up;

    // EyePosition, FocusPosition (ie. it will convert this into a direction), UpDirection
    m_viewMatrix = glm::lookAtLH(eye, at, up);

    // we could move this logic out to main()
    if (m_isFirstCall)
    {
        m_isFirstCall = false;
        m_lastViewMatrix = m_viewMatrix;
    }
}

void Camera::SetPerspectiveVars(const PerspectiveVars& perspectiveVars)
{
    // equivalent to DirectX::XMMatrixPerspectiveFovLH()
    m_projMatrix = glm::perspectiveLH_ZO(
        perspectiveVars.m_fovy,
        perspectiveVars.m_aspect,
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);

    m_zNear = perspectiveVars.m_zNear;
    m_zFar = perspectiveVars.m_zFar;
    m_aspect = perspectiveVars.m_aspect;
    m_fov = perspectiveVars.m_fovy;
}

void Camera::SetOrthographic(const glm::vec2& xRange, const glm::vec2& yRange, float zNear, float zFar)
{
    m_projMatrix = glm::orthoLH_ZO(
        xRange[0], xRange[1],
        yRange[0], yRange[1], 
        zNear,
        zFar);

    m_zNear = zNear;
    m_zFar = zFar;
    m_aspect = 0;
    // m_fov unset
}
