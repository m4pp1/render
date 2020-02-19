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

    Camera();

    void LookAt(const DirectX::XMVECTOR& eye, const DirectX::XMVECTOR& at, const DirectX::XMVECTOR& up); // nb. at = eye + look
    void SetPerspectiveVars(const PerspectiveVars& perspectiveVars);

    void EndFrame() { m_lastViewMatrix = m_viewMatrix; }
    const DirectX::XMMATRIX& GetLastViewMatrix() const { return m_lastViewMatrix; }

    const DirectX::XMMATRIX& GetViewMatrix() const { return m_viewMatrix; }
    const DirectX::XMVECTOR& GetEyePos() const { return m_eyePos; }
    const DirectX::XMVECTOR& GetAtPos() const { return m_atPos; }
    const DirectX::XMMATRIX& GetProjMatrix() const { return m_projMatrix; }
    float GetZNear() const { return m_zNear; }
    float GetZFar() const { return m_zFar; }
    float GetAspect() const { return m_aspect; }

private:
    DirectX::XMMATRIX m_viewMatrix;
    DirectX::XMMATRIX m_projMatrix;
    DirectX::XMVECTOR m_eyePos, m_atPos;
    float m_zNear, m_zFar, m_aspect;
  
    DirectX::XMMATRIX m_lastViewMatrix;
    bool m_isFirstCall;
};