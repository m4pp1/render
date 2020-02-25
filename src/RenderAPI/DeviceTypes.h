// types previously in Device.h
// moved out to reduce dependencies on Device.h
#pragma once
#include "stdafx.h"

class Device;
class Camera;

// see cbPerView in CommonMatrix.hlsl
struct PerViewConstantBuffer
{
    DirectX::XMMATRIX   m_view, m_proj;
    DirectX::XMMATRIX   m_invView, m_invProj;
    DirectX::XMFLOAT2   m_depthPlanes;
    DirectX::XMFLOAT2   m_specPowerRange;
};

// see cbPerObjectGeneric in GenericVertex.hlsl
struct PerObjectVertexConstantBuffer
{
    DirectX::XMMATRIX   m_world;
    DirectX::XMMATRIX   m_worldView;
    DirectX::XMMATRIX   m_worldViewProjection;      // was XMFLOAT4X4
    DirectX::XMMATRIX   m_prevWorldViewProjection;  // this will only be USED if VELOCITY is defined in the shader, but we need the struct to be a known size
};

struct CameraVars
{
    CameraVars()
        : m_activeCamera(nullptr)
    {
    }

    void Set(Camera* camera, DirectX::XMVECTOR cameraOffset);

    Camera*             m_activeCamera;
    DirectX::XMMATRIX   m_jitter;
    DirectX::XMMATRIX   m_currView;
    DirectX::XMMATRIX   m_currViewProj; // jitter applied
    DirectX::XMMATRIX   m_lastViewProj;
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
    DeviceRenderTargetFormat_DefaultColourTarget = DeviceRenderTargetFormat_ARGB_Float,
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

// strictly needn't just be used for passes, name suits current purpose though
struct PassTiming
{
    const char* name;
    uint32_t time; // usec
};
typedef std::vector<PassTiming> PassTimingVector;
