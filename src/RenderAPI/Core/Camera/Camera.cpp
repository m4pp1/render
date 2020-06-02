// very basics (for wrong dx): http://www.directxtutorial.com/Lesson.aspx?lessonid=9-4-5

#include "stdafx.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Device.h"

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
    m_projMatrix = glm::perspectiveLH(
        perspectiveVars.m_fovy,
        perspectiveVars.m_aspect,
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);

#if 0 // tried this, as it seems to match the dx more. obvs had to chav dimensions in
    m_projMatrix = glm::perspectiveFovLH(
        perspectiveVars.m_fovy,
        (float)Device::Get()->GetWidth(),
        (float)Device::Get()->GetHeight(),
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);
#endif

#if 1 // this is clearly terrible, but fixes our lighting for now
    DirectX::XMMATRIX matrix = DirectX::XMMatrixPerspectiveFovLH(
        perspectiveVars.m_fovy,
        perspectiveVars.m_aspect,
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);
    m_projMatrix = (glm::matrix&)matrix;
#endif

    m_zNear = perspectiveVars.m_zNear;
    m_zFar = perspectiveVars.m_zFar;
    m_aspect = perspectiveVars.m_aspect;
}
