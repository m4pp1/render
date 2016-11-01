#include "stdafx.h"
#pragma once

class Camera : public AlignedClass
{
public:
    struct PerspectiveVars
    {
        PerspectiveVars()
            :   m_fovy(DirectX::XMConvertToRadians(45.0f))
            ,   m_aspect(1.0f)
            ,   m_zNear(0.1f)
            ,   m_zFar(10000.0f)
        {
        }

        float m_fovy;
        float m_aspect;
        float m_zNear;
        float m_zFar;
    };

    friend class Device;
    Camera();

    void LookAt(const DirectX::XMVECTOR& eye, const DirectX::XMVECTOR& at, const DirectX::XMVECTOR& up); // nb. at = eye + look
    void SetPerspectiveVars(const PerspectiveVars& perspectiveVars);

    const DirectX::XMMATRIX& GetViewMatrix() const { return m_viewMatrix; }
    const DirectX::XMVECTOR& GetEyePos() const { return m_eyePos; }

private:
    // nb. don't use 'DirectX::XMMATRIX' members or class can't easily be 'new'd
    DirectX::XMMATRIX m_viewMatrix;
    DirectX::XMMATRIX m_perspectiveMatrix;
    DirectX::XMVECTOR m_eyePos;
};