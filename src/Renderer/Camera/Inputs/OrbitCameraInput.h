#pragma once

#include "stdafx.h"
#include "Renderer/Camera/Inputs/BaseCameraInput.h"

class OrbitCameraInput : public BaseCameraInput
{
public:
    OrbitCameraInput();

    void Init();
    void SetRot(const DirectX::XMFLOAT3& rot) { m_cameraRot = rot; }
    void SetZoom(const float zoom) { m_cameraZoom = zoom; }

    void InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius);
    void UpdateCameraFromVars(Camera* camera);
    void UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData);
    void DebugRender(Device* device);

private:
    DirectX::XMFLOAT3   m_cameraRot;
    float               m_cameraZoom;
    DirectX::XMVECTOR   m_sceneCentre;
    float               m_sceneRadius;
};
