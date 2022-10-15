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

// THIS IS VERY WIP [probably this makes more sense to be in 'class Frustum', esp as it's only debug code
// see comment in Light.cpp's CalculateClipRectForCamera()
void Camera::CalculateFrustumPoints(glm::vec3* frustumPoints, const CalculateFrustumParams& frustumParams) const
{
    if (frustumParams.useLegacy)
    {
        // - approach from link in CalculateClipRectForCamera()
        // - supported by http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-extracting-the-planes/
        //   (though he builds the right/up/look differently)
        // - this is giving points which seem negated in x look (yaw) and y look (pitch) flips when you 180
        //   they also rotate around the look vector (roll) as you yaw

        float ar = m_aspect;
        float fov = m_fov;
#if 0
        // reducing the far plane distance helps with zoom (because it reduces the bounding extents)
        // but as we pull back we can then see the geometry is further than the far plane so is clipped :P
        float nearDist = 0.01f, farDist = 10.0f; // obviously these should come from source (but we've already junked them)
#else
        float nearDist = frustumParams.legacyNearClip, farDist = frustumParams.legacyFarClip;
#endif
    //float nearDist = m_zNear, farDist = m_zFar;

        float doubleTanFovOverTwo = 2 * tan(fov / 2.0f); // tbh doubling this and then halving it everwhere is kinda insane

        float hNear = doubleTanFovOverTwo * nearDist; // nearHalfHeight
        float wNear = hNear * ar;

        float hFar = doubleTanFovOverTwo * farDist; // farHalfWidth
        float wFar = hFar * ar;

        const glm::matrix& sceneCameraMatrix = GetViewMatrix();
        glm::vec3 cameraPos = GetEyePos();
#if 1
        // glm is column-major so we need to access like this >_<
        glm::vec3 cameraRight = glm::row(sceneCameraMatrix, 0);
        glm::vec3 cameraUp = glm::row(sceneCameraMatrix, 1);
        glm::vec3 cameraLook = glm::row(sceneCameraMatrix, 2);
#else
        // vector building from http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-implementation/
        glm::vec3 cameraLook = -(m_eyePos - m_atPos); // negate is mine as his nc/fc calculations subtract
        cameraLook = glm::normalize(cameraLook);

        glm::vec3 cameraRight = glm::cross(m_lookAtUp, cameraLook); // note: comments indicate his operator* is cross product
        cameraRight = glm::normalize(cameraRight);

        glm::vec3 cameraUp = glm::cross(cameraLook, cameraRight);
#endif

        cameraRight = glm::normalize(cameraRight);
        cameraUp = glm::normalize(cameraUp);
        cameraLook = glm::normalize(cameraLook);

        glm::vec3 centreFar = cameraPos + (cameraLook * farDist);
        glm::vec3 topLeftFar = centreFar + (cameraUp * (hFar / 2.0f)) - (cameraRight * (wFar / 2.0f));
        glm::vec3 topRightFar = centreFar + (cameraUp * (hFar / 2.0f)) + (cameraRight * (wFar / 2.0f));
        glm::vec3 botLeftFar = centreFar - (cameraUp * (hFar / 2.0f)) - (cameraRight * (wFar / 2.0f));
        glm::vec3 botRightFar = centreFar - (cameraUp * (hFar / 2.0f)) + (cameraRight * (wFar / 2.0f));

        glm::vec3 centreNear = cameraPos + (cameraLook * nearDist);
        glm::vec3 topLeftNear = centreNear + (cameraUp * (hNear / 2.0f)) - (cameraRight * (wNear / 2.0f));
        glm::vec3 topRightNear = centreNear + (cameraUp * (hNear / 2.0f)) + (cameraRight * (wNear / 2.0f));
        glm::vec3 botLeftNear = centreNear - (cameraUp * (hNear / 2.0f)) - (cameraRight * (wNear / 2.0f));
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
    else
    {
        // use approach from https://stackoverflow.com/questions/45143729/get-world-coordinates-of-frustum-from-matrix (and elsewhere tbh)
        // applying the perspective divide from the fixes, also listed here https://stackoverflow.com/questions/24085238/how-to-draw-frustum-in-opengl

        glm::matrix projView = m_projMatrix * m_viewMatrix; // note: projview, not viewproj

        // gl ndc z clip range is -1 to 1, dx is 0 to 1 says https://github.com/Microsoft/DirectXMath/issues/45
        // 0 also looks correct using CalculateFrustumPoints() in DebugPass.cpp
        static float zNear = 0;
        static glm::vec4 CubeCoordinates[8]
        {
#if 0 // original (tbh sane) order (per-line comments are mine)
            // https://learn.microsoft.com/en-us/windows/win32/direct3d10/d3d10-graphics-programming-guide-resources-coordinates
            // says top of screen is positive, bottom of screen is negative
            glm::vec4(-1.0f, -1.0f,  1.0f, 1.0f), // bot left  far
            glm::vec4(-1.0f,  1.0f,  1.0f, 1.0f), // top left  far
            glm::vec4( 1.0f,  1.0f,  1.0f, 1.0f), // top right far
            glm::vec4( 1.0f, -1.0f,  1.0f, 1.0f), // bot right far
            glm::vec4(-1.0f, -1.0f, -1.0f, 1.0f), // bot left  near
            glm::vec4(-1.0f,  1.0f, -1.0f, 1.0f), // top left  near
            glm::vec4( 1.0f,  1.0f, -1.0f, 1.0f), // top right near
            glm::vec4( 1.0f, -1.0f, -1.0f, 1.0f), // bot right near
#else // values in my strange order
            // near z=0 looks more sensible in a debug render. though afaik ndc near z should be -1
            glm::vec4( 1.0f, -1.0f, zNear, 1.0f), // bot right near
            glm::vec4( 1.0f,  1.0f, zNear, 1.0f), // top right near
            glm::vec4(-1.0f, -1.0f, zNear, 1.0f), // bot left  near
            glm::vec4(-1.0f,  1.0f, zNear, 1.0f), // top left  near

            glm::vec4( 1.0f, -1.0f,  1.0f, 1.0f), // bot right far
            glm::vec4( 1.0f,  1.0f,  1.0f, 1.0f), // top right far
            glm::vec4(-1.0f, -1.0f,  1.0f, 1.0f), // bot left  far
            glm::vec4(-1.0f,  1.0f,  1.0f, 1.0f), // top left  far
#endif
        };

        glm::mat4 InvertedViewProjectionMatrix = glm::inverse(projView);

        for (uint32_t i = 0; i < 8; ++i)
        {
            glm::vec4 v4 = InvertedViewProjectionMatrix * CubeCoordinates[i];
#if 1
            frustumPoints[i] = v4 / v4.w;
#else // sanity check: how i would have done it - very long winded ;)
            frustumPoints[i] = glm::transform(glm::vec3(CubeCoordinates[i].x, CubeCoordinates[i].y, CubeCoordinates[i].z), InvertedViewProjectionMatrix);
#endif
        }
    }
}
