/*
 * several refs here as my maths is awful
 * - plane extraction: 
 *   - https://stackoverflow.com/questions/12836967/extracting-view-frustum-planes-hartmann-gribbs-method
 *     which links to https://fgiesen.wordpress.com/2012/08/31/frustum-planes-from-the-projection-matrix/
 *     and http://www8.cs.umu.se/kurser/5DV051/HT12/lab/plane_extraction.pdf
 *   - rastertek fudges the matrix using 'SCREEN_DEPTH' here, which seems to be the far plane anyway?!
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp 
 *   - this looks like a more modern equivalent 
 *     https://github.com/turanszkij/WickedEngine/blob/master/WickedEngine/wiFrustum.cpp
 *   > ended up most happy with this though, which is more in line with what i was expecting, and uses (modern) DirectX types  
 *     BoundingFrustum::BoundingFrustum(CXMMATRIX transform)
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp
 *
 * - intersection tests
 *   - legacy D3DX version
 *     http://www.rastertek.com/dx10tut16.html 
 *   - more up to date version
 *     this uses XMVectorGetX(XMPlaneDotCoord()) for the test, so gets a boolean response
 *     https://github.com/turanszkij/WickedEngine/blob/master/WickedEngine/wiFrustum.cpp has a 
 *   - this uses SIMD throughout, which is cute, but has no early out and is IMO less readable
 *     inline ContainmentType XM_CALLCONV BoundingFrustum::Contains( FXMVECTOR Point ) const
 *     https://github.com/Microsoft/DirectXMath/blob/master/Inc/DirectXCollision.inl
 *   > BoundingFrustum::Encloses() tests here
 *     again, this works for me, and has nice early outs
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.cpp
 *     note this also uses
 *     https://github.com/matt77hias/MAGE/blob/95b031752f559f40d397f27d47150e93735dfd59/MAGE/Math/src/geometry/bounding_volume.hpp
 */

#include "stdafx.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/DeviceTypes.h"
#include "Maths/MiscGLM.h"

Frustum::Frustum(const Camera& camera)
{
    const glm::matrix& view = (glm::matrix&)camera.GetViewMatrix();
    const glm::matrix& proj = (glm::matrix&)camera.GetProjMatrix();
    glm::matrix viewProj = glm::mul(view, proj);

    viewProj = glm::transpose(viewProj);

    m_planes[Left]  = viewProj[3] + viewProj[0];
    m_planes[Right] = viewProj[3] - viewProj[0];

    m_planes[Top]    = viewProj[3] - viewProj[1];
    m_planes[Bottom] = viewProj[3] + viewProj[1];

    m_planes[Near] = viewProj[2];
    m_planes[Far] = viewProj[3] - viewProj[2];

    for (int i = 0; i < Num_Planes; ++i)
        m_planes[i] = glm::normalize(m_planes[i]);
}

bool Frustum::Test(const glm::vec3& point) const
{
    glm::vec4 point4(point.x, point.y, point.z, 1);

    for (int i = 0; i < Num_Planes; ++i)
    {
        float dot = glm::dot(m_planes[i], point4);
        if (dot < 0.0f)
            return false;
    }

    return true;
}

bool Frustum::Test(const glm::vec3& point, const float radius) const
{
    glm::vec4 point4(point.x, point.y, point.z, 1);

    for (int i = 0; i < Num_Planes; ++i)
    {
        float dot = glm::dot(m_planes[i], point4);
        if (dot < -radius)
            return false;
    }

    return true;
}

bool Frustum::Test(const Bounds& bounds) const
{
    for (int i = 0; i < Num_Planes; ++i)
    {
        // MaxPointAlongNormal is 'intersects'. use Min instead for 'entirely contains'
        glm::vec3 p = bounds.MaxPointAlongNormal(m_planes[i]);
        float dot = glm::dot(m_planes[i], glm::vec4(p.x, p.y, p.z, 1)); // DirectX::XMPlaneDotCoord(m_planes[i], p);
        if (dot < 0.0f)
            return false;
    }

    return true;
}

// multiple paths, comment in CalculateClipRect() provides some context
void Frustum::CalculatePoints(const Camera& camera, const CalculatePointsParams& params, Points& outPoints)
{
    if (params.useLegacy)
    {
        // legacy path: the key advantage here is we can override the clip planes.
        // this assumes a perspective camera (as we use aspect and fov)
        // 
        // - approach from link in CalculateClipRectForCamera()
        // - supported by http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-extracting-the-planes/
        //   (though he builds the right/up/look differently)

        float ar = camera.GetAspect();
        float fov = camera.GetFOV();
        float nearDist = params.legacyNearClip, farDist = params.legacyFarClip;

        float doubleTanFovOverTwo = 2 * tan(fov / 2.0f); // tbh doubling this and then halving it everwhere is kinda insane

        float hNear = doubleTanFovOverTwo * nearDist; // nearHalfHeight
        float wNear = hNear * ar;

        float hFar = doubleTanFovOverTwo * farDist; // farHalfWidth
        float wFar = hFar * ar;

        const glm::matrix& sceneCameraMatrix = camera.GetViewMatrix();
        glm::vec3 cameraPos = camera.GetEyePos();

        // glm is column-major so we need to access like this >_<
        glm::vec3 cameraRight = glm::row(sceneCameraMatrix, 0);
        glm::vec3 cameraUp = glm::row(sceneCameraMatrix, 1);
        glm::vec3 cameraLook = glm::row(sceneCameraMatrix, 2);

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

        outPoints.points[0] = botRightNear;
        outPoints.points[1] = topRightNear;
        outPoints.points[2] = botLeftNear;
        outPoints.points[3] = topLeftNear;

        outPoints.points[4] = botRightFar;
        outPoints.points[5] = topRightFar;
        outPoints.points[6] = botLeftFar;
        outPoints.points[7] = topLeftFar;
    }
    else
    {
        // construct points by inverse projection of ndc-space coordinates
        //
        // - approach from https://stackoverflow.com/questions/45143729/get-world-coordinates-of-frustum-from-matrix (and elsewhere tbh)
        //   applying the perspective divide from the fixes, also listed here https://stackoverflow.com/questions/24085238/how-to-draw-frustum-in-opengl

        // i think this is effectively viewProj, and we could use glm::mul() but we've inherited the gl ordering
        // (tbh both glm::mul() and glm::transform() are fairly horrific currently, but were at least running on android)
        glm::matrix projView = camera.GetProjMatrix() * camera.GetViewMatrix();

        // - https://learn.microsoft.com/en-us/windows/win32/direct3d10/d3d10-graphics-programming-guide-resources-coordinates
        //   says top of screen is positive, bottom of screen is negative
        // - gl ndc z clip range is -1 to 1, dx is 0 to 1 says https://github.com/Microsoft/DirectXMath/issues/45
        //   0 also looks correct using CalculateFrustumPoints() in DebugPass.cpp
        // - values below were reordered given the above notes to match the order used by the useLegacy path
        const float zNear = 0;
        static glm::vec4 ndcCoordinates[8]
        {
            glm::vec4( 1.0f, -1.0f, zNear, 1.0f), // bot right near
            glm::vec4( 1.0f,  1.0f, zNear, 1.0f), // top right near
            glm::vec4(-1.0f, -1.0f, zNear, 1.0f), // bot left  near
            glm::vec4(-1.0f,  1.0f, zNear, 1.0f), // top left  near

            glm::vec4( 1.0f, -1.0f,  1.0f, 1.0f), // bot right far
            glm::vec4( 1.0f,  1.0f,  1.0f, 1.0f), // top right far
            glm::vec4(-1.0f, -1.0f,  1.0f, 1.0f), // bot left  far
            glm::vec4(-1.0f,  1.0f,  1.0f, 1.0f), // top left  far
        };

        glm::mat4 InvertedViewProjectionMatrix = glm::inverse(projView);

        for (uint32_t i = 0; i < 8; ++i)
        {
            glm::vec4 v4 = InvertedViewProjectionMatrix * ndcCoordinates[i];

            // below is a cheaper
            // outPoints.points[i] = glm::transform(glm::vec3(ndcCoordinates[i].x, ndcCoordinates[i].y, ndcCoordinates[i].z), InvertedViewProjectionMatrix);
            outPoints.points[i] = v4 / v4.w;
        }
    }
}

// attempt to form a clip rect for the shadowmap which encapsulates the scene camera's view
// - taken from first reply to https://gamedev.stackexchange.com/questions/193929/how-to-move-the-shadow-map-with-the-camera
// - which links to
//   - http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-extracting-the-planes/
//   - https://community.khronos.org/t/calculating-tight-ortho-projection-matrix-for-shadow-mapping/105588
void Frustum::CalculateClipRect(const Camera& sceneCamera, const Camera& lightCamera, const float zNear, const float zFar, ClipRange& outClipRange)
{
    // get the worldspace scene camera frustum points
    CalculatePointsParams frustumParams;
    frustumParams.useLegacy = true; // don't use NDC method, we want to be able to mess with far clip
    frustumParams.legacyNearClip = zNear;
    frustumParams.legacyFarClip = zFar;

    Points frustumPoints;
    CalculatePoints(sceneCamera, frustumParams, frustumPoints);

    const glm::matrix& sceneCameraMatrix = sceneCamera.GetViewMatrix();

    // transform them to the light camera's viewspace
    glm::matrix lightView = lightCamera.GetViewMatrix();
    glm::vec3 frustumToLightView[8];
    for (int i = 0; i < 8; i++)
    {
        // equivalent to: frustumToLightView[i] = glm::transform(frustumPoints[i], lightView);
        frustumToLightView[i] = lightView * glm::vec4(frustumPoints.points[i], 1.0f);
    }

    // calculate bounding
    glm::vec3 vMin = { INFINITY,  INFINITY ,  INFINITY };
    glm::vec3 vMax = { -INFINITY, -INFINITY , -INFINITY };
    for (int i = 0; i < 8; ++i)
    {
        vMin.x = std::min(vMin.x, frustumToLightView[i].x);
        vMin.y = std::min(vMin.y, frustumToLightView[i].y);
        vMin.z = std::min(vMin.z, frustumToLightView[i].z);

        vMax.x = std::max(vMax.x, frustumToLightView[i].x);
        vMax.y = std::max(vMax.y, frustumToLightView[i].y);
        vMax.z = std::max(vMax.z, frustumToLightView[i].z);
    }

    outClipRange.xRange[0] = vMin.x;
    outClipRange.xRange[1] = vMax.x;

    outClipRange.yRange[0] = vMin.y;
    outClipRange.yRange[1] = vMax.y;

    // note: 
    // - original code uses -vMax.z, -vMin.z
    // - mjp advocated the same, and calls out the values should be negative in the first place
    outClipRange.zRange[0] = vMin.z;
    outClipRange.zRange[1] = vMax.z;
}

// - this could have been in Light or Camera, but it feels like it should be with all the other shadow bounds related code.
// - really the 'mucking around building world space directions based on flags' parts should be in Light
// - we only actually need the 'ShadowParams::CPP', but the nested structs make it fiddly to forward declare
void Frustum::SetupLightCamera(const Camera& sceneCamera, const Light& light, const ShadowParams& shadowParams, Camera& outLightCamera)
{
    const ShadowParams::CPP& cppShadowParams = shadowParams.m_cpp;

#if 0 // disable when working with GLOBAL_POS_LIGHT, as it disables shadows anyway
    assert(!m_isPoint); // TODO: handle point light camera setup
#endif

    glm::vec3 cameraPos;
    glm::vec3 dodgyUpVector(0, 1, 0); // TODO:
    if (light.m_isPoint)
    {
        #if 0 // tie to the scene camera for sanity checking
        cameraPos = sceneCamera->GetEyePos();
        #else // take from light position
        cameraPos = -light.m_vector * cppShadowParams.cameraLookScale;
        #endif
    }
    else
    {
        // in some rather peculiar logic i seem to have decided that my lights are in viewspace
        // unless you set m_worldSpaceDirectional, see DeviceLight::Init() for proof
        glm::vec3 worldSpaceLightVector;
        if (light.m_worldSpaceDirectional)
        {
            // use the vector directly
            worldSpaceLightVector = light.m_vector;
        }
        else
        {
            // transform viewspace into worldspace
            glm::matrix sceneCameraViewMatrix = sceneCamera.GetViewMatrix();
            glm::matrix_clear_translation(sceneCameraViewMatrix);

            glm::matrix invViewMatrix = glm::inverse(sceneCameraViewMatrix);
            worldSpaceLightVector = glm::transform(light.m_vector, invViewMatrix);
        }

        // note
        // - doesn't currently handle position lights
        // - look scale is negative, so we don't need an additional negate
        // - the look *at* is hardcoded value 'cameraAt', isn't relative to camera
        cameraPos = worldSpaceLightVector * cppShadowParams.cameraLookScale;
    }

    #if 0 // seemed smart, but appears to be unncessary
    glm::vec3 forward = glm::normalize(shadowParams.cameraAt - cameraPos);
    glm::vec3 right = -glm::cross(forward, dodgyUpVector);
    dodgyUpVector = glm::cross(forward, right);
    #endif

    assert(cppShadowParams.inited);

    glm::vec3 cameraLook = sceneCamera.GetAtPos() - sceneCamera.GetEyePos();
    if (cppShadowParams.forceCameraAt)
        outLightCamera.LookAt(cameraPos, cppShadowParams.cameraAt/*sceneCamera->GetAtPos()*/, dodgyUpVector);
    else
        outLightCamera.LookAt(sceneCamera.GetEyePos(), sceneCamera.GetEyePos() + light.m_vector, dodgyUpVector);

    // generate a clip rect from sceneCamera, which we'll then pass to SetOrthographic()
    ClipRange clipRange;
    if (cppShadowParams.useFixedOrthoBounds)
    {
        clipRange.xRange = glm::vec2(-cppShadowParams.orthoXY, cppShadowParams.orthoXY);
        clipRange.yRange = glm::vec2(-cppShadowParams.orthoXY, cppShadowParams.orthoXY);
        clipRange.zRange = glm::vec2(cppShadowParams.orthoZNear, cppShadowParams.orthoZFar);
    }
    else
    {
        // ** set orthoZFar = 20.0 for this **
        CalculateClipRect(sceneCamera, outLightCamera, cppShadowParams.orthoZNear, cppShadowParams.orthoZFar, clipRange);
    }

    #if 1
    outLightCamera.SetOrthographic(clipRange.xRange, clipRange.yRange, clipRange.zRange[0], clipRange.zRange[1]);
    #else // fudgy setup to check my problem isn't with ortho projection (this doesn't use the clip i've carefully calculated :P)
    Camera::PerspectiveVars vars;
    vars.m_fovy = lightCamera.GetFOV();
    vars.m_aspect = lightCamera.GetAspect();
    vars.m_zNear = lightCamera.GetZNear();
    vars.m_zFar = lightCamera.GetZFar();
    outLightCamera.SetPerspectiveVars(vars);
    #endif
}
