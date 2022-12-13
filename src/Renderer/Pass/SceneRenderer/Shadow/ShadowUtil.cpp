/*
 * - except the plumbing, the heftiest chunk of shadow code is generating a decent shadow (camera) matrix to use during casting and receiving 
 *   (receiving: applying that same 'light camera' matrix to your geometry and depth comparing to see if we hit a caster before we hit the geometry we are rendering)
 * - the key thing (especially when not using cascades, but it applies there too) is to make sure your caster camera view is clipped to
 *   game camera (players) view as best as possible as this gives the best chance of decent shadow resolution
 * 
 * approaches
 * - i've seen several approaches to this (many are gl, which has coordinate system differences, eg. up vector is {1,0,0}, internal ortho matrix build is different
 * - the comment in CalculateClipRect() describes what i've leant on.
 *   it's not clear if the poster ever actually got it working.
 *   my major stumbling point with cascades was getting 'off by one' in Shadows.hlsl's CalculateBlends() meaning we sampled outside the correct cascade.
 *   i've just layered cascades onto this
 * - mjp helping: https://gamedev.net/forums/topic/505893-orthographic-projection-for-shadow-mapping/505893/
 *   the history for this file contains an attempt at mjp's solution
 * - https://github.com/emeiri/ogldev/blob/master/tutorial49/tutorial49.cpp
 *   this is an actual working implementation which closely resembles what i went for (well, it builds with some hacks) in gl
 * - nvidia https://developer.download.nvidia.com/SDK/10.5/opengl/src/cascaded_shadow_maps/doc/cascaded_shadow_maps.pdf
 *   - source code: https://developer.download.nvidia.com/SDK/10.5/opengl/screenshots/samples/cascaded_shadow_maps.html
 *   - uses funky thinks like shadow2DArray(), which lets the api do the depth compare for you
 *   - iirc it explicitly uses pow() cascade depths, which is probably a good mindset to be in
 * - ms: https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps
 *   - source code: https://github.com/walbourn/directx-sdk-samples/blob/main/CascadedShadowMaps11/CascadedShadowMaps11.cpp
 *   - bit of a hairy read, but you can pick at it and learn quite a lot.
 *     generally the terms used turn up in the source code's comments
 *   - the cascade selection is far better than what i have here (both the dot() and beyond)
 * - mjp detail: https://therealmjp.github.io/posts/shadow-maps/
 *   - iirc not read this yet
 */

#include "stdafx.h"
#include "Renderer/Pass/SceneRenderer/Shadow/ShadowUtil.h"
#include "RenderAPI/Core/Camera/Shadows.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "RenderAPI/Core/Light/Light.h"
#include "Maths/MiscGLM.h"
#include "System/Log.h"

//#define DEBUG_SHADOWUTIL_LOGGING
//#define DEBUG_SHADOWUTIL_BUILD_PERSP_INSTEAD_OF_ORTHO // generally a bad idea

// calculate worldspace points from game camera's frustum
struct FrustumPoints
{
    struct Params
    {
        bool useLegacy;
        float legacyNearClip;
        float legacyFarClip;
    };

    glm::vec3 points[8];

    // multiple paths, comment in CalculateClipRect() provides some context
    FrustumPoints(const Camera& camera, const Params& params)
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

            points[0] = botRightNear;
            points[1] = topRightNear;
            points[2] = botLeftNear;
            points[3] = topLeftNear;

            points[4] = botRightFar;
            points[5] = topRightFar;
            points[6] = botLeftFar;
            points[7] = topLeftFar;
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
                glm::vec4(1.0f, -1.0f, zNear, 1.0f), // bot right near
                glm::vec4(1.0f,  1.0f, zNear, 1.0f), // top right near
                glm::vec4(-1.0f, -1.0f, zNear, 1.0f), // bot left  near
                glm::vec4(-1.0f,  1.0f, zNear, 1.0f), // top left  near

                glm::vec4(1.0f, -1.0f,  1.0f, 1.0f), // bot right far
                glm::vec4(1.0f,  1.0f,  1.0f, 1.0f), // top right far
                glm::vec4(-1.0f, -1.0f,  1.0f, 1.0f), // bot left  far
                glm::vec4(-1.0f,  1.0f,  1.0f, 1.0f), // top left  far
            };

            glm::mat4 InvertedViewProjectionMatrix = glm::inverse(projView);

            for (uint32_t i = 0; i < 8; ++i)
            {
                glm::vec4 v4 = InvertedViewProjectionMatrix * ndcCoordinates[i];

                // below is a cheaper
                // outPoints.points[i] = glm::transform(glm::vec3(ndcCoordinates[i].x, ndcCoordinates[i].y, ndcCoordinates[i].z), InvertedViewProjectionMatrix);
                points[i] = v4 / v4.w;
            }
        }
    }
};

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

// form a clip rect for the shadowmap which encapsulates the scene camera's view (which we can use to build our ortho matrix)
// - taken from first reply to https://gamedev.stackexchange.com/questions/193929/how-to-move-the-shadow-map-with-the-camera
// - which links to
//   - http://www.lighthouse3d.com/tutorials/view-frustum-culling/geometric-approach-extracting-the-planes/
//   - https://community.khronos.org/t/calculating-tight-ortho-projection-matrix-for-shadow-mapping/105588
struct ClipRange
{
    glm::vec2 xRange;
    glm::vec2 yRange;
    glm::vec2 zRange;

    void CalculateClipRect(const Camera& sceneCamera, const Camera& lightCamera, const float zNear, const float zFar, DebugQueue* debugQueue)
    {
        // get the worldspace scene camera frustum points
        FrustumPoints::Params frustumParams;
        frustumParams.useLegacy = true; // don't use NDC method, we want to be able to mess with far clip
        frustumParams.legacyNearClip = zNear;
        frustumParams.legacyFarClip = zFar;

        FrustumPoints frustumPoints(sceneCamera, frustumParams);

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

        xRange[0] = vMin.x;
        xRange[1] = vMax.x;

        yRange[0] = vMin.y;
        yRange[1] = vMax.y;

        // note: 
        // - original code uses -vMax.z, -vMin.z
        // - mjp advocated the same, and calls out the values should be negative in the first place
        zRange[0] = vMin.z;
        zRange[1] = vMax.z;
    }
};

// - this could have been in Light or Camera, but it feels like it should be with all the other shadow bounds related code.
// - really the 'mucking around building world space directions based on flags' parts should be in Light
// - we only actually need the 'ShadowConstants::CPP', but the nested structs make it fiddly to forward declare
void SetupLightCamera(const Camera& sceneCamera, const Light& light, const ShadowConstants& shadowParams, Camera& outLightCamera, const int debugCascadeIndex, DebugQueue* debugQueue)
{
    const ShadowConstants::CPP& cppShadowParams = shadowParams.m_cpp;

#if 0 // disable when working with GLOBAL_POS_LIGHT, as it disables shadows anyway
    assert(!m_isPoint); // TODO: handle point light camera setup
#endif

    glm::vec3 lightCameraPos;
    glm::vec3 upVector(0, 1, 0);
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

    glm::vec3 cameraLook = sceneCamera.GetAtPos() - sceneCamera.GetEyePos();
    float zFarBoost = 0;
    if (cppShadowParams.forceCameraAt)
        outLightCamera.LookAt(lightCameraPos, cppShadowParams.cameraAt/*sceneCamera->GetAtPos()*/, upVector);
    else
    {
#if 1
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
        clipRange.CalculateClipRect(sceneCamera, outLightCamera, cppShadowParams.orthoZNear, zFar, debugQueue);
    }

#ifdef DEBUG_SHADOWUTIL_LOGGING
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

#if !defined(DEBUG_SHADOWUTIL_BUILD_PERSP_INSTEAD_OF_ORTHO)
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

// it is kinda weird that shadowConstants is being modified here, but tbh not that strange ('constants' here really means 'not changing much, tweakable, likely in a constantbuffer anyway)
void SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, ShadowConstants& shadowConstants, DebugQueue* debugQueue, Camera& outLightCamera)
{
#if 1
    ShadowConstants data(shadowConstants);

#ifdef CASCADING_SHADOW_MAPS
    //if (data.m_cpp.useFixedOrthoBounds)
    //    data.m_cpp.orthoXY = data.m_hlsl.cascadeDistances[cascade]; // not really what the values were intended for, but it's something. useFixedOrthoBounds check elsewhere is correct.
    //else
        data.m_cpp.orthoZFar = data.m_cpp.cascadeDistances[cascade];
#endif

#if 0 // for a worldspace light, the position and vector aren't used anyway
    // scene camera will be a camera at the hit position
    // then back up by per-cascade distance
    ShadowConstants dummyParams(*this);
    dummyParams.m_cpp.forceCameraAt = true;
    dummyParams.m_cpp.cameraAt = hitPos;

    Camera dummyCamera;
    dummyCamera.LookAt(sceneCamera.GetAtPos(), hitPos, glm::vec3(0,1,0));
    
    /*data*/dummyParams.m_cpp.cameraLookScale = data.m_hlsl.cascadeDistances[cascade];
    
    SetupLightCamera(dummyCamera, light, hitPos, dummyParams, outLightCamera, cascade, debugQueue);
#else
    SetupLightCamera(sceneCamera, light, data, outLightCamera, cascade, debugQueue);
#endif

#else // pass 'this' directly. we don't need to adjust orthoZFar any more, plus we can then write distances
    Frustum::SetupLightCamera(sceneCamera, light, hitPos, *this, outLightCamera, cascade, debugQueue);
#endif

    // copy cascade distances from cpp to hlsl
    // several implementations transform these to values to 'eye space' versions, which just seems to reduce them slightly.
    // likely i'm missing something here
    // for now, just copy them so if we need to do something to them later, we can
    for (int i = 0; i < ShadowConstants::NumCascades; ++i)
        shadowConstants.m_hlsl.m_cascadeDistances[i] = data.m_cpp.cascadeDistances[i];

    shadowConstants.m_hlsl.m_frozenViewMatrix = sceneCamera.GetViewMatrix();
}
