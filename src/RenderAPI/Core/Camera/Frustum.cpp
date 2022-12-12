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
#include "RenderAPI/Core/Camera/Shadows.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Device.h" // TEMP
#include "Maths/MiscGLM.h"
#include "System/Log.h"

//#define TUTORIAL49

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

static void CalculateMinMax(glm::vec3* points, const size_t numPoints, glm::vec3& outMin, glm::vec3& outMax)
{
    outMin = {  INFINITY,  INFINITY ,  INFINITY };
    outMax = { -INFINITY, -INFINITY , -INFINITY };

    for (size_t i = 0; i < numPoints; ++i)
    {
#if 0 // test later?
        outMin = glm::min(outMin, points[i]);
        outMax = glm::max(outMax, points[i]);
#else
        outMin.x = std::min(outMin.x, points[i].x);
        outMin.y = std::min(outMin.y, points[i].y);
        outMin.z = std::min(outMin.z, points[i].z);

        outMax.x = std::max(outMax.x, points[i].x);
        outMax.y = std::max(outMax.y, points[i].y);
        outMax.z = std::max(outMax.z, points[i].z);
#endif
    }
}


// attempt to form a clip rect for the shadowmap which encapsulates the scene camera's view
// - taken from first reply to https://gamedev.stackexchange.com/questions/193929/how-to-move-the-shadow-map-with-the-camera
// - which links to
//   - http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-extracting-the-planes/
//   - https://community.khronos.org/t/calculating-tight-ortho-projection-matrix-for-shadow-mapping/105588
void Frustum::CalculateClipRect(const Camera& sceneCamera, const Camera& lightCamera, const float zNear, const float zFar, ClipRange& outClipRange, DebugQueue* debugQueue)
{
    // get the worldspace scene camera frustum points
    CalculatePointsParams frustumParams;
    frustumParams.useLegacy = true; // don't use NDC method, we want to be able to mess with far clip
    frustumParams.legacyNearClip = zNear;
    frustumParams.legacyFarClip = zFar;

    Points frustumPoints;
    CalculatePoints(sceneCamera, frustumParams, frustumPoints);

#if 1 // either this should be off in release, or the functions should be noop
    if (debugQueue)
    {
        debugQueue->AddSphere(sceneCamera.GetAtPos(), 0.01f);

        debugQueue->AddCube(frustumPoints.points);

        debugQueue->AddSphere(frustumPoints.points[3], 0.005f); // top left near
        debugQueue->AddSphere(frustumPoints.points[0], 0.010f); // bottom right near
    }
#endif

    const glm::matrix& sceneCameraMatrix = sceneCamera.GetViewMatrix();

    // transform them to the light camera's viewspace
    glm::matrix lightView = lightCamera.GetViewMatrix();
    glm::vec3 frustumToLightView[8];
    for (int i = 0; i < 8; i++)
    {
        // equivalent to: frustumToLightView[i] = glm::transform(frustumPoints.points[i], lightView);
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
// - we only actually need the 'ShadowConstants::CPP', but the nested structs make it fiddly to forward declare
void Frustum::SetupLightCamera(const Camera& sceneCamera, const Light& light, const ShadowConstants& shadowParams, Camera& outLightCamera, const int debugCascadeIndex, DebugQueue* debugQueue)
{
    const ShadowConstants::CPP& cppShadowParams = shadowParams.m_cpp;

#if 0 // disable when working with GLOBAL_POS_LIGHT, as it disables shadows anyway
    assert(!m_isPoint); // TODO: handle point light camera setup
#endif

    glm::vec3 lightCameraPos;
    glm::vec3 upVector(0, 1, 0); // TODO:
    if (light.m_isPoint)
    {
        #if 0 // tie to the scene camera for sanity checking
        lightCameraPos = sceneCamera->GetEyePos();
        #else // take from light position
        lightCameraPos = -light.m_vector * cppShadowParams.cameraLookScale;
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
            worldSpaceLightVector = glm::normalize(light.m_vector); // TODO: all of these should be normalized >_<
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
        lightCameraPos = worldSpaceLightVector * cppShadowParams.cameraLookScale;
    }

    assert(cppShadowParams.inited);

#if 0 // possibly i've messed up, but this doesn't improve landscape and causes problems (with current values) in terrain, so i'm leaving this
    //
    // https://gamedev.net/forums/topic/505893-orthographic-projection-for-shadow-mapping/505893/
    // - mjp's implementation
    //   he has sample code on the same page which has lost it's formatting
    //   the OP posts his interpretation on the next page, which still has problems
    // - i'm still not getting negative min/max values, which both approaches have suggested should happen,
    //   which strikes me as strange (though i think he's saying that is a right hand coordinate system issue, i use left-handed)
    // - i'd also somehow imagined it would improve when looking accross the map, 
    //   but that doesn't make any sense as the light always defines the direction, not the viewer :P
    // - with useDistanceOverrideAsNearClipOffset on
    //   - set orhoZFar at ~10 and use distanceOffset 10 to push camera behind viewer to handle 'shadow caster is behind camera'
    //   - bias can be 0.5 instead of 0.05 now otherwise we get shadow artefacts on the main object
    // - with it off, set distanceOverride directly to ~10
    // - nearClipOffset is for pushing the camera behind the viewer, 
    // - hopefully cascading shadow maps would improve both casess

    float nearClip = sceneCamera.GetZNear();
    float farClip = sceneCamera.GetZFar();
    const bool useDistanceOverrideAsNearClipOffset = true;

    // Figure out the world-space location of all 8 corners of the view frustum (this tutorial can show you how to do it)

    CalculatePointsParams pointsParams;
    #if 1
    pointsParams.useLegacy = true;
    nearClip = pointsParams.legacyNearClip = shadowParams.m_cpp.orthoZNear;
    farClip = pointsParams.legacyFarClip = shadowParams.m_cpp.orthoZFar;
    #else
    pointsParams.useLegacy = false;
    #endif

    if (!useDistanceOverrideAsNearClipOffset && cppShadowParams.distanceOverride)
        farClip = pointsParams.legacyFarClip = cppShadowParams.distanceOverride;

    Points wsSceneCameraPoints;
    CalculatePoints(sceneCamera, pointsParams, wsSceneCameraPoints);

    // Find the centroid of the frustum (add all points together, divide by 8)

    glm::vec3 wsSceneCameraCentroid = glm::zero<glm::vec3>();
    for (int i = 0; i < 8; ++i)
        wsSceneCameraCentroid += wsSceneCameraPoints.points[i];
    wsSceneCameraCentroid *= (1.0f / 8.0f);

    // Start at the centroid, and move back in the opposite direction of the light by an amount equal to the camera's farClip. 
    // This is the temporary working position for the light

    #if 1 // generic approach
    glm::vec3 wsLook(glm::normalize(-lightCameraPos));
    #else // simpler case for testing
    assert(light.m_isPoint == false);
    assert(light.m_worldSpaceDirectional == true);
    glm::vec3 wsLook = glm::normalize(light.m_vector);
    #endif

    #if 0
    glm::vec3 wsTempWorkingPos = wsSceneCameraCentroid - (wsLook * farClip);
    #else // sample code uses a custom farClip just here (ie. not in the sceneCamera matrix), didn't seem to help
    float nearClipOffset = useDistanceOverrideAsNearClipOffset ? cppShadowParams.distanceOverride : 0.0f;
    float distFromCentroid = farClip + nearClipOffset;
    glm::vec3 wsTempWorkingPos = wsSceneCameraCentroid - (wsLook * distFromCentroid);
    #endif

    // Create a view matrix using a LookAt function. 
    // The position is the temporary working position derived in the last step, the lookAt point is the centroid.
    // (my note: i seem to get a positive look.w regardless, idk if this is the problem)

    outLightCamera.LookAt(wsTempWorkingPos, wsSceneCameraCentroid, glm::vec3(0, 1, 0));
    const glm::matrix& tempViewMatrix = outLightCamera.GetViewMatrix();

    // Use this view matrix to find the location of the frustum corners with respect to our temporary working position 
    // (multiply the positions with the view matrix)

    glm::vec3 vsTempPoints[8]; // strictly 'light space'
    for (int i = 0; i < 8; ++i)
        vsTempPoints[i] = glm::transform(wsSceneCameraPoints.points[i], tempViewMatrix);

    // Loop through the 8 light-space frustum corners we just calculated, and find the Min and Max X, Y, and Z.

    glm::vec3 vsTempMin, vsTempMax;
    CalculateMinMax(vsTempPoints, 8, vsTempMin, vsTempMax);

    // Create an off-center orthographic projection matrix (using glOrtho) based on the min and max values. 
    // Left would be min X, Right would be the max X, 
    // Bottom would be min Y, Top would be max Y, 
    // near would -maxZ, far would -minZ.

    outLightCamera.SetOrthographic(
        glm::vec2(vsTempMin.x, vsTempMax.x),
        glm::vec2(vsTempMin.y, vsTempMax.y),
        #if 0
        -tempMax.z - nearClipOffset,
        -tempMin.z
        #else // since i still have positive numbers, i seem to have to use this
        vsTempMin.z - nearClipOffset,
        vsTempMax.z
        #endif
    );

    // Use these view and projection matrices to render geometry to the shadow buffer.
#else
    glm::vec3 cameraLook = sceneCamera.GetAtPos() - sceneCamera.GetEyePos();
    float zFarBoost = 0;
    if (cppShadowParams.forceCameraAt)
        outLightCamera.LookAt(lightCameraPos, cppShadowParams.cameraAt/*sceneCamera->GetAtPos()*/, upVector);
    else
    {
#ifdef TUTORIAL49
        outLightCamera.LookAt(glm::vec3(0,0,0), light.m_vector, upVector);
#elif 1
        // quirk: this doesn't use cameraLookScale
        // bad: light.m_vector is assumed to be worldspace
        outLightCamera.LookAt(sceneCamera.GetEyePos(), sceneCamera.GetEyePos() + light.m_vector, upVector);
#else
        glm::vec3 wsLightVector(light.m_vector); // wrong, but at least documented :P
        glm::vec3 wsAt = sceneCamera.GetEyePos();
        glm::vec3 wsEye = wsAt + (wsLightVector * cppShadowParams.cameraLookScale);

        // this works fine until we want a positive cppShadowParams.cameraLookScale, when the look vector flips
        outLightCamera.LookAt(wsEye, wsAt, upVector);
        zFarBoost = -cppShadowParams.cameraLookScale; // if we push the camera back, we need to increase far clip the same amount or we'll see less
#endif
    }

    // restrict debug vis to one cascade. fiddly to actually use because of the freeze logic (ie. set value, press '1' to unfreeze for a frame, view)
    if (cppShadowParams.debugCascade != -1 && cppShadowParams.debugCascade != debugCascadeIndex)
        debugQueue = nullptr;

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
        float zFar = cppShadowParams.orthoZFar;
        //if (cppShadowParams.distanceOverride)
        //    zFar = cppShadowParams.distanceOverride;
        //
        //zFar += zFarBoost;

        // ** set orthoZFar = 20.0 for this **
        glm::vec3 normalizedLightVector = glm::normalize(light.m_vector);
#if 0
        lightCameraPos = sceneCamera.GetEyePos();



        float zNear = sceneCamera.GetZNear();
        zFar  = 10.0f; // use a distance which hasn't been massacred
        zNear -= cppShadowParams.orthoZFar;

        CalculateClipRect(sceneCamera, outLightCamera, zNear, zFar, clipRange, debugQueue);
#elif 0
        lightCameraPos = sceneCamera.GetEyePos();
        lightCameraPos -= normalizedLightVector * cppShadowParams.orthoZFar;
        outLightCamera.LookAt(lightCameraPos, /*lightCameraPos*/sceneCamera.GetEyePos() + light.m_vector, upVector);

        Camera dummy;
        dummy.LookAt(sceneCamera.GetEyePos(), sceneCamera.GetEyePos() + glm::normalize(light.m_vector) * 1.0f, glm::vec3(0,1,0));
        dummy.LookAt(sceneCamera.GetEyePos(), sceneCamera.GetEyePos() + glm::normalize(light.m_vector) * 2.0f, glm::vec3(0,1,0));
        dummy.LookAt(lightCameraPos, /*lightCameraPos*/sceneCamera.GetEyePos() + light.m_vector, upVector);

        zFar = 10.0f + cppShadowParams.orthoZFar;
        CalculateClipRect(/*sceneCamera*/dummy, outLightCamera, cppShadowParams.orthoZNear, zFar, clipRange);
#elif 0 // adjust the scene camera position for each cascade based on the hit position
        zFar = shadowParams.m_hlsl.cascadeDistances[debugCascadeIndex]; // previously i'd done this in ShadowConstants::SetupLightCamera(), but i'm trying to get rid of that hack

        glm::vec3 sceneCameraPos;
        sceneCameraPos = hitPos - (normalizedLightVector * cppShadowParams.orthoZFar);

        Camera dummySceneCamera;
        dummySceneCamera.LookAt(sceneCameraPos, hitPos, upVector);
        // eek - i haven't set the projection matrix, this will just use the default for now

        // restrict debug vis to one cascade. fiddly to actually use because of the freeze logic (ie. set value, press '1' to unfreeze for a frame, view)
        if (cppShadowParams.debugCascade != -1 && cppShadowParams.debugCascade != debugCascadeIndex)
            debugQueue = nullptr;

        CalculateClipRect(dummySceneCamera, outLightCamera, cppShadowParams.orthoZNear, zFar, clipRange, debugQueue);

        ShadowConstants& nonConstShadowParams = const_cast<ShadowConstants&>(shadowParams);
        glm::vec3 p = sceneCameraPos;
        p = glm::transform(p, outLightCamera.GetViewMatrix());
        //p = glm::transform(p, sceneCamera.GetProjMatrix());
        nonConstShadowParams.m_hlsl.fixedCascadeDistances[debugCascadeIndex] = p.z;
#elif 0 // subdivide scene camera's frustum along z
        float totalZNear = cppShadowParams.orthoZNear;
        float totalZFar = glm::length(hitPos - sceneCamera.GetAtPos());

        float fStart = (float)(debugCascadeIndex + 0) / (float)ShadowConstants::NumCascades;
        float fEnd   = (float)(debugCascadeIndex + 1) / (float)ShadowConstants::NumCascades;

        float totalZRange = totalZFar - totalZNear;
        float customZNear = (fStart * totalZRange) + totalZNear;
        float customZFar  = (fEnd * totalZRange) + totalZNear;

        //ShadowConstants& nonConstShadowParams = const_cast<ShadowConstants&>(shadowParams);
        //nonConstShadowParams.m_hlsl.cascadeDistances[debugCascadeIndex] = 

        //float customZNear = shadowParams.m_hlsl.cascadeDistances[debugCascadeIndex];
        //float customZFar = (debugCascadeIndex < 3) ? shadowParams.m_hlsl.cascadeDistances[debugCascadeIndex + 1] : 100.0f;

        CalculateClipRect(sceneCamera, outLightCamera, customZNear, customZFar, clipRange, debugQueue);

        ShadowConstants& nonConstShadowParams = const_cast<ShadowConstants&>(shadowParams);
        glm::vec3 v(0, 0, customZFar);
        //v = glm::transform(v, sceneCamera.GetViewMatrix());
        nonConstShadowParams.m_hlsl.cascadeDistances[debugCascadeIndex] = v.z;
#elif !defined(TUTORIAL49)
        CalculateClipRect(sceneCamera, outLightCamera, cppShadowParams.orthoZNear, zFar, clipRange, debugQueue);
#else
        int indexReorder[8] = 
        {
            0, // bottom right near
            2, // bottom left  near
            1, // top    right near
            3, // top    left  near

            4, // bottom right far
            6, // bottom left  far
            5, // top    right far
            7, // top    left  far
        };
        glm::vec3 ws[8];
        glm::matrix sceneCam = sceneCamera.GetViewMatrix();
        glm::matrix invSceneCam = glm::inverse(sceneCam);

        float ar = 1.0f / sceneCamera.GetAspect(); // his ar is height/width, my Device::GetAspect() is width/height
        //ar = (float)Device::Get()->GetHeight() / (float)Device::Get()->GetWidth();
        float fov = sceneCamera.GetFOV() * 2.0f; // i think my fov is half what it's expecting

        float tanHalfHFOV = tanf(fov / 2.0f);
        float tanHalfVFOV = tanf((fov * ar) / 2.0f);

        const ShadowConstants::HLSL& hlsl = shadowParams.m_hlsl;
        float cascadeZN = debugCascadeIndex ? hlsl.cascadeDistances[debugCascadeIndex - 1] : 0;
        float cascadeZF = hlsl.cascadeDistances[debugCascadeIndex];

        float xn = cascadeZN * tanHalfHFOV;
        float xf = cascadeZF * tanHalfHFOV;
        float yn = cascadeZN * tanHalfVFOV;
        float yf = cascadeZF * tanHalfVFOV;

        glm::vec4 frustumCorners[8] =
        {
            // near face
            glm::vec4( xn,  yn, cascadeZN, 1.0),
            glm::vec4(-xn,  yn, cascadeZN, 1.0),
            glm::vec4( xn, -yn, cascadeZN, 1.0),
            glm::vec4(-xn, -yn, cascadeZN, 1.0),

            // far face
            glm::vec4( xf,  yf, cascadeZF, 1.0),
            glm::vec4(-xf,  yf, cascadeZF, 1.0),
            glm::vec4( xf, -yf, cascadeZF, 1.0),
            glm::vec4(-xf, -yf, cascadeZF, 1.0)
        };

        glm::vec4 frustumCornersL[8];

        float minX = std::numeric_limits<float>::max();
        float maxX = std::numeric_limits<float>::min();
        float minY = std::numeric_limits<float>::max();
        float maxY = std::numeric_limits<float>::min();
        float minZ = std::numeric_limits<float>::max();
        float maxZ = std::numeric_limits<float>::min();

        for (int j = 0; j < 8; j++)
        {
            glm::vec4 vW = invSceneCam * frustumCorners[j]; // inverse view matrix, ie. move from view space to world space

            ws[indexReorder[j]] = glm::vec3(vW);

            frustumCornersL[j] = outLightCamera.GetViewMatrix() * vW;

            minX = std::min(minX, frustumCornersL[j].x);
            maxX = std::max(maxX, frustumCornersL[j].x);
            minY = std::min(minY, frustumCornersL[j].y);
            maxY = std::max(maxY, frustumCornersL[j].y);
            minZ = std::min(minZ, frustumCornersL[j].z);
            maxZ = std::max(maxZ, frustumCornersL[j].z);
        }

        clipRange.xRange[0] = minX;
        clipRange.xRange[1] = maxX;

        clipRange.yRange[0] = minY;
        clipRange.yRange[1] = maxY;

        clipRange.zRange[0] = minZ;
        clipRange.zRange[1] = maxZ;

        if (debugQueue)
            debugQueue->AddCube(ws);

        glm::vec4 vView(0, 0, hlsl.cascadeDistances[debugCascadeIndex], 1.0f);
        glm::vec4 vClip = sceneCamera.GetProjMatrix() * vView;

        ShadowConstants::HLSL& nonConstHlsl = const_cast<ShadowConstants::HLSL&>(shadowParams.m_hlsl);
        nonConstHlsl.fixedCascadeDistances[debugCascadeIndex] = vClip.z;
#endif
    }

#if 1
    lightCameraPos = sceneCamera.GetEyePos();
    glm::vec3 cameraAt = /*lightCameraPos + light.m_vector*/outLightCamera.GetAtPos();

    Log("cascade=%d cameraPos=%.02f,%.02f,%.02f cameraTarget=%.02f,%.02f,%.02f zFar:%6.02f clipRanges x:%6.2f,%6.2f y:%6.2f,%6.2f z:%6.2f,%6.2f\n",
        debugCascadeIndex,
        lightCameraPos.x, lightCameraPos.y, lightCameraPos.z,
        cameraAt.x, cameraAt.y, cameraAt.z,
        cppShadowParams.orthoZFar,
        clipRange.xRange[0], clipRange.xRange[1],
        clipRange.yRange[0], clipRange.yRange[1],
        clipRange.zRange[0], clipRange.zRange[1]);
#endif

    // #TERRIBLE_FAR_CLIP_HACK
    if (cppShadowParams.distanceOverride)
    {
        clipRange.zRange[0] = -2.0f;//cppShadowParams.distanceOverride; // amount to pull the back by relative to the camera position (probably factor in 'zfar' rly)
        clipRange.zRange[1] = cppShadowParams.distanceOverride;//20.0f; 
        //clipRange.zRange[1] = 10.0f + cppShadowParams.orthoZFar;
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
#endif
}
