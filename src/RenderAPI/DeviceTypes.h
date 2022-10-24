// types previously in Device.h
// moved out to reduce dependencies on Device.h
#pragma once
#include "stdafx.h"

class Device;
class Camera;

// see cbPerView in CommonMatrix.hlsl
struct PerViewConstantBuffer
{
    glm::matrix         m_view, m_proj;
    glm::matrix         m_invView, m_invProj;
    glm::vec2           m_depthPlanes;
    glm::vec2           m_specPowerRange;
};

// see cbPerObjectGeneric in GenericVertex.hlsl
struct PerObjectVertexConstantBuffer
{
    glm::matrix         m_world;
    glm::matrix         m_worldView;
    glm::matrix         m_worldViewProjection;      // was XMFLOAT4X4
    glm::matrix         m_prevWorldViewProjection;  // this will only be USED if VELOCITY is defined in the shader, but we need the struct to be a known size
};

struct CameraVars
{
    CameraVars()
        : m_activeCamera(nullptr)
    {
    }

    void Set(Camera* camera, const glm::vec3& cameraOffset);

    Camera*             m_activeCamera;
    glm::matrix         m_jitter;
    glm::matrix         m_currView;
    glm::matrix         m_currViewProj; // jitter applied
    glm::matrix         m_lastViewProj;
};

// dx11 style rect: where right is confusingly a width if x is 0
struct ScissorRect
{
    int left, top, right, bottom;

    int GetWidth() const { return (right - left); }
    int GetHeight() const { return (bottom - top); }
};

enum DeviceRenderTargetFormat
{
    DeviceRenderTargetFormat_BackBufferCompatible,
    DeviceRenderTargetFormat_ARGB_Float,
    DeviceRenderTargetFormat_ARGB_U8,
    DeviceRenderTargetFormat_ARGB_U8_Linear,
    DeviceRenderTargetFormat_R_Float,
    DeviceRenderTargetFormat_R_U8_Linear,
    DeviceRenderTargetFormat_RG_U8_Linear,
    DeviceRenderTargetFormat_RG_U16_Linear,
    DeviceRenderTargetFormat_RG_U16_Float,

    num_DeviceRenderTargetFormat,

    // these could be redefined to _U8 versions if you don't want bloom etc. postprocessing
#ifdef ANDROID
    DeviceRenderTargetFormat_DefaultColourTarget = DeviceRenderTargetFormat_ARGB_U8,
#else
    DeviceRenderTargetFormat_DefaultColourTarget = DeviceRenderTargetFormat_ARGB_Float,
#endif
    DeviceRenderTargetFormat_DefaultMonoTarget = DeviceRenderTargetFormat_R_Float,
};

enum DeviceTopology
{
    DeviceTopology_Points,
    DeviceTopology_TriList,
    DeviceTopology_TriStrip,
    DeviceTopology_LineList,

    num_DeviceTopology
};

struct ShadowParams
{
    ShadowParams();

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

        //
        static const size_t NumCascades = 4;
        float               cascadeDistances[NumCascades];

        // when non-zero, this will override orthoZFar (useful if something else is setting orthoZFar dynamically)
        float               distanceOverride;
    } m_cpp;

    // ShadowGlobals
    struct HLSL
    {
        float               m_shadowBias;
        float               m_shadowStrength;
    } m_hlsl;
};

class DeviceAttachable
{
public:
    virtual void Attach(Device* device) {}
    virtual void Detach(Device* device) {}
};

// tbh, this could possibly merge with DeviceAttachable
class DeviceInitable
{
public:
    virtual void Init(Device* device) {}
    virtual void Done(Device* device) {}
    virtual void BeginView(Device* device) {}
    virtual void SetCamera(Camera* camera) {}
};

// dependency clunk: Resources needs to be cleaned up before we clean up our managers
class ResourcesWrapper
{
public:
    virtual void Init() = 0;
    virtual void Done() = 0;
};

// strictly needn't just be used for passes, name suits current purpose though
struct PassTiming
{
    const char* name;
    uint32_t time; // usec
};
typedef std::vector<PassTiming> PassTimingVector;
