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

// THIS IS VERY WIP
// see comment in Light.cpp's CalculateClipRectForCamera()
void Camera::CalculateFrustumPoints(glm::vec3* frustumPoints) const
{
    float ar = m_aspect;
    float fov = m_fov;
    float nearDist = 0.01f, farDist = 100.0f; // obviously these should come from source (but we've already junked them)
    //float nearDist = m_zNear, farDist = m_zFar;

    float doubleTanFovOverTwo = 2 * tan(fov / 2.0f); // tbh doubling this and then halving it everwhere is kinda insane

    float hNear = doubleTanFovOverTwo * nearDist; // nearHalfHeight
    float wNear = hNear * ar;

    float hFar = doubleTanFovOverTwo * farDist; // farHalfWidth
    float wFar = hFar * ar;

    const glm::matrix& sceneCameraMatrix = GetViewMatrix();
    glm::vec3 cameraPos = GetEyePos();
    glm::vec3 cameraRight = sceneCameraMatrix[0]; // probably add these as helpers
    glm::vec3 cameraUp = sceneCameraMatrix[1];
    glm::vec3 cameraLook = sceneCameraMatrix[2];

    cameraRight = glm::normalize(cameraRight);
    cameraUp = glm::normalize(cameraUp);
    cameraLook = glm::normalize(cameraLook);    

    glm::vec3 centreFar = cameraPos + (cameraLook * farDist);
    glm::vec3 topLeftFar =  centreFar + (cameraUp * (hFar / 2.0f)) - (cameraRight * (wFar / 2.0f));
    glm::vec3 topRightFar = centreFar + (cameraUp * (hFar / 2.0f)) + (cameraRight * (wFar / 2.0f));
    glm::vec3 botLeftFar =  centreFar - (cameraUp * (hFar / 2.0f)) - (cameraRight * (wFar / 2.0f));
    glm::vec3 botRightFar = centreFar - (cameraUp * (hFar / 2.0f)) + (cameraRight * (wFar / 2.0f));

    glm::vec3 centreNear = cameraPos + (cameraLook * nearDist);
    glm::vec3 topLeftNear =  centreNear + (cameraUp * (hNear / 2.0f)) - (cameraRight * (wNear / 2.0f));
    glm::vec3 topRightNear = centreNear + (cameraUp * (hNear / 2.0f)) + (cameraRight * (wNear / 2.0f));
    glm::vec3 botLeftNear =  centreNear - (cameraUp * (hNear / 2.0f)) - (cameraRight * (wNear / 2.0f));
    glm::vec3 botRightNear = centreNear - (cameraUp * (hNear / 2.0f)) + (cameraRight * (wNear / 2.0f));

    //glm::vec3 frustumCentre = (centreFar - centreNear) * 0.5f;

    frustumPoints[0] = botRightNear;
    frustumPoints[1] = topRightNear;
    frustumPoints[2] = botLeftNear;
    frustumPoints[3] = topLeftNear;

    frustumPoints[4] = botRightFar;
    frustumPoints[5] = topRightFar;
    frustumPoints[6] = botLeftFar;
    frustumPoints[7] = topLeftFar;
}
