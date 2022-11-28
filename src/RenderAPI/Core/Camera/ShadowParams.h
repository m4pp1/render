#pragma once
#include "stdafx.h"

#define CASCADING_SHADOW_MAPS

class Camera;
struct Light;
class DebugQueue;

// largely constant (but tweakable) shadow data
struct ShadowParams
{
    ShadowParams();

    static const size_t NumCascades = 4;

    // CPP variables for building matrix
    struct CPP
    {
        bool                inited = false;

        // distance scale factor for the shadow camera
        float               cameraLookScale;

        // ability to force the camera target, else will calculate from light vector (ie. light camera's look vector)
        bool                forceCameraAt;
        glm::vec3           cameraAt;

        // ability to force the orthographic camera bounds (clip rect), else we'll attempt to calculate them using the scene camera
        bool                useFixedOrthoBounds;
        float               orthoXY;
        float               orthoZNear;
        float               orthoZFar;

        // when non-zero, this will override orthoZFar (useful if something else is setting orthoZFar dynamically)
        float               distanceOverride;

        int                 debugCascade;
    } m_cpp;

    // ShadowGlobals
    struct HLSL
    {
        glm::matrix         m_frozenViewMatrix;

        float               m_shadowBias;
        float               m_shadowStrength;
        float               m_cascadeDepthBias, m_padding1;

        float               cascadeDistances[NumCascades];
        float               fixedCascadeDistances[NumCascades]; // TODO: this is terrible. the originals should be in CPP and we should just have these in HLSL

        glm::vec3           m_viewSpaceHitPos;
        float               m_padding2;
    } m_hlsl;

    // helper, to handle cascade varying
    void                    SetupLightCamera(const Camera& sceneCamera, const Light& light, const glm::vec3& hitPos, const int cascade, DebugQueue* debugQueue, Camera& outLightCamera);
};

// more per-framey data which needs to persist from the shadow generation to the main pass which uses it
struct ShadowData
{
    struct CascadeData
    {
        glm::matrix         m_view;
        glm::matrix         m_proj;
    };

    struct LightData
    {
        int                 m_lightIndex;
        CascadeData         m_cascades[ShadowParams::NumCascades];
    };

    LightData               m_lightData; // ultimately may become an array, if we have more than one shadow casting light
    ShadowParams::HLSL      m_hlsl;
};
