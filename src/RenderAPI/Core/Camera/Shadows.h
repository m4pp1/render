#pragma once
#include "stdafx.h"

#define CASCADING_SHADOW_MAPS

class Camera;
struct Light;
class DebugQueue;
class TextureSampler;

// largely constant (but tweakable) shadow data
struct ShadowConstants
{
    ShadowConstants();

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

        //
        float               cascadeDistances[NumCascades];

        int                 debugCascade;
    } m_cpp;

    // ShadowGlobals
    struct HLSL
    {
        glm::matrix         m_frozenViewMatrix;

        float               m_shadowBias;
        float               m_shadowStrength;
        float               m_cascadeDepthBias, m_padding1;

        float               m_cascadeDistances[NumCascades]; // implemented as a float4 in hlsl, so don't change NumCascades :P
    } m_hlsl;

    // helper, to handle cascade varying
    void                    SetupLightCamera(const Camera& sceneCamera, const Light& light, const int cascade, DebugQueue* debugQueue, Camera& outLightCamera);
};

// data which needs to persist from the shadow casting pass to the shadow receiver pass
struct ShadowAttachData
{
    ShadowAttachData()
        : m_shadowConfigID(-1)
        , m_textureSampler(nullptr)
        , m_SRV(nullptr)
    {
    }

    int                     m_shadowConfigID;
    TextureSampler*         m_textureSampler;
    void*                   m_SRV;
};

// more per-framey data which needs to persist from the shadow generation to the main pass which uses it
struct ShadowFameData
{
    struct CascadeData
    {
        glm::matrix         m_view;
        glm::matrix         m_proj;
    };

    struct LightData
    {
        int                 m_lightIndex;
        CascadeData         m_cascades[ShadowConstants::NumCascades];
    };

    LightData               m_lightData; // ultimately may become an array, if we have more than one shadow casting light
    ShadowConstants::HLSL      m_hlsl;

    const CascadeData*      GetCascadeData(int lightIndex) const;
};

// used during a lighting apply pass (again, likely we can roll these in with something else - untangling things first)
struct ShadowCallback
{
    virtual const ShadowAttachData* GetAttachData() = 0; // potentially we could store the data here instead (the derived class does that anyway)
    virtual const ShadowFameData* GetFrameData() = 0;
};
