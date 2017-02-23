#pragma once
#include "stdafx.h"
#include "System/Input.h"

class Camera;
class Device;

class BaseCameraInput
{
public:
    struct CommonCameraData
    {
        float   m_moveSpeed;
        float   m_rotateSpeed;
        float   m_mouseSpeedMultiplier;
    };

    BaseCameraInput() {}

    virtual void InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius) = 0;
    virtual void UpdateCameraFromVars(Camera* camera) = 0;
    virtual void UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData) = 0;
    virtual void DebugRender(Device* device) = 0;
};
