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

    // moved from ShadowConstants struct
    void SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, ShadowConstants& shadowConstants, DebugQueue* debugQueue, Camera& outLightCamera);
}
