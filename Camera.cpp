// very basics (for wrong dx): http://www.directxtutorial.com/Lesson.aspx?lessonid=9-4-5

#include "stdafx.h"
#include "Camera.h"

Camera::Camera()
{
    LookAt(
        DirectX::XMFLOAT3(0, 0, -1),
        DirectX::XMFLOAT3(0, 0, 0),
        DirectX::XMFLOAT3(0, 1, 0) );

    SetPerspectiveVars(PerspectiveVars());
}

void Camera::LookAt(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& at, const DirectX::XMFLOAT3& up)
{
    DirectX::FXMVECTOR fxmEye = DirectX::XMLoadFloat3(&eye);
    DirectX::FXMVECTOR fxmAt  = DirectX::XMLoadFloat3(&at);
    DirectX::FXMVECTOR fxmUp  = DirectX::XMLoadFloat3(&up);

    // EyePosition, FocusPosition (ie. it will convert this into a direction), UpDirection
    DirectX::XMMATRIX temp = DirectX::XMMatrixLookAtLH(fxmEye, fxmAt, fxmUp); // LH_ODD
    DirectX::XMStoreFloat4x4(&m_viewMatrix, temp);
}

void Camera::SetPerspectiveVars(const PerspectiveVars& perspectiveVars)
{
    DirectX::XMMATRIX temp = DirectX::XMMatrixPerspectiveFovLH( // LH_ODD
        perspectiveVars.m_fovy,
        perspectiveVars.m_aspect,
        perspectiveVars.m_zNear,
        perspectiveVars.m_zFar);
    DirectX::XMStoreFloat4x4(&m_perspectiveMatrix, temp);
}
