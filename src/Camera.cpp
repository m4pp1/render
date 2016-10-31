// very basics (for wrong dx): http://www.directxtutorial.com/Lesson.aspx?lessonid=9-4-5

#include "stdafx.h"
#include "Camera.h"

Camera::Camera()
{
    m_eyePos = DirectX::XMFLOAT4(0, 0, -1, 1);
    LookAt(
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0,-1)),
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0)),
        DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 1, 0)));

    SetPerspectiveVars(PerspectiveVars());
}

void Camera::LookAt(const DirectX::XMVECTOR& eye, const DirectX::XMVECTOR& at, const DirectX::XMVECTOR& up)
{
    DirectX::XMStoreFloat4(&m_eyePos, eye);
    // EyePosition, FocusPosition (ie. it will convert this into a direction), UpDirection
    DirectX::XMMATRIX temp = DirectX::XMMatrixLookAtLH(eye, at, up);
    DirectX::XMStoreFloat4x4(&m_viewMatrix, temp);
}

void Camera::SetPerspectiveVars(const PerspectiveVars& perspectiveVars)
{
    DirectX::XMMATRIX temp = DirectX::XMMatrixPerspectiveFovLH(
        perspectiveVars.m_fovy,
        perspectiveVars.m_aspect,
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);
    DirectX::XMStoreFloat4x4(&m_perspectiveMatrix, temp);
}
