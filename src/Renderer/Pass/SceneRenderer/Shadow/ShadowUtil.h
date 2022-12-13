#pragma once
#include "stdafx.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Camera/Shadows.h"

namespace ShadowUtil
{
    // static support methods: points
    struct CalculatePointsParams
    {
        bool useLegacy;
        float legacyNearClip;
        float legacyFarClip;
    };
    struct Points
    {
        glm::vec3 points[8]; // we don't really need a struct, but it's easier to debug than passing in a glm::vec3*
    };
    static void CalculatePoints(const Camera& camera, const CalculatePointsParams& params, Points& outPoints);

    // static support methods: clip rect
    struct ClipRange
    {
        glm::vec2 xRange;
        glm::vec2 yRange;
        glm::vec2 zRange;
    };
    static void CalculateClipRect(const Camera& sceneCamera, const Camera& lightCamera, const float zNear, const float zFar, ClipRange& outClipRange, DebugQueue* debugQueue);

    // static helper for setting up light camera using above methods
    static void SetupLightCamera(const Camera& sceneCamera, const Light& light, const ShadowConstants& shadowParams, Camera& outLightCamera, const int debugCascadeIndex, DebugQueue* debugQueue);

    // moved from ShadowConstants struct
    void SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, ShadowConstants& shadowConstants, DebugQueue* debugQueue, Camera& outLightCamera);
}
