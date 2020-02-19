// very basics (for wrong dx): http://www.directxtutorial.com/Lesson.aspx?lessonid=9-4-5

#include "stdafx.h"
#include "RenderAPI/Core/Camera/Camera.h"

Camera::Camera()
    : m_isFirstCall(true)
{
    m_eyePos = DirectX::XMLoadFloat4(&DirectX::XMFLOAT4(0, 0, -1, 1));
    LookAt(
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0,-1)),
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0)),
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0)));

    SetPerspectiveVars(PerspectiveVars());
}

void Camera::LookAt(const DirectX::XMVECTOR& eye, const DirectX::XMVECTOR& at, const DirectX::XMVECTOR& up)
{
    m_eyePos = eye;
    m_atPos = at;

    // EyePosition, FocusPosition (ie. it will convert this into a direction), UpDirection
    m_viewMatrix = DirectX::XMMatrixLookAtLH(eye, at, up);

    // we could move this logic out to main()
    if (m_isFirstCall)
    {
        m_isFirstCall = false;
        m_lastViewMatrix = m_viewMatrix;
    }
}

void Camera::SetPerspectiveVars(const PerspectiveVars& perspectiveVars)
{
    m_projMatrix = DirectX::XMMatrixPerspectiveFovLH(
        perspectiveVars.m_fovy,
        perspectiveVars.m_aspect,
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);

    m_zNear = perspectiveVars.m_zNear;
    m_zFar = perspectiveVars.m_zFar;
    m_aspect = perspectiveVars.m_aspect;
}
