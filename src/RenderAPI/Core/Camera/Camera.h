#include "stdafx.h"
#pragma once

class Camera : public AlignedClass
{
public:
    struct PerspectiveVars
    {
        PerspectiveVars()
            :   m_fovy(glm::radians(45.0f))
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

    // view matrix (world -> view)
    void LookAt(const glm::vec3& eye, const glm::vec3& at, const glm::vec3& up); // nb. at = eye + look

    // projection matrix (view -> clip)
    void SetPerspectiveVars(const PerspectiveVars& perspectiveVars);
    // at a push we could add OrthoVars, but i /think/ we need both in some cases. an ortho camera is only just about a Camera (ie. aspect and fov are ?)
    // potentially we could also derive PerspCamera and OrthoCamera
    void SetOrthographic(const glm::vec2& xRange, const glm::vec2& yRange, float zNear, float zFar); 

    void EndFrame() { m_lastViewMatrix = m_viewMatrix; }
    const glm::matrix& GetLastViewMatrix() const { return m_lastViewMatrix; }

    // member accessors
    const glm::matrix& GetViewMatrix() const { return m_viewMatrix; }
    const glm::vec3& GetEyePos() const { return m_eyePos; } // TODO: this could use m_viewMatrix[3], and we could expose other rows (beware: this would be columns, as glm is column-major"
    const glm::vec3& GetAtPos() const { return m_atPos; }
    const glm::matrix& GetProjMatrix() const { return m_projMatrix; }
    float GetZNear() const { return m_zNear; }
    float GetZFar() const { return m_zFar; }
    float GetAspect() const { return m_aspect; }
    float GetFOV() const { return m_fov; }

private:
    glm::matrix m_viewMatrix;
    glm::matrix m_projMatrix;
    glm::vec3 m_eyePos, m_atPos;
    glm::vec3 m_lookAtUp; // not a reliable up vector, just what was given to LookAt()
    float m_zNear, m_zFar, m_aspect, m_fov;
  
    glm::matrix m_lastViewMatrix;
    bool m_isFirstCall;
};