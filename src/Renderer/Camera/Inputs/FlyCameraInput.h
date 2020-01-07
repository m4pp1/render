#pragma once
#include "stdafx.h"
#include "Renderer/Camera/Inputs/BaseCameraInput.h"

class FlyCameraInput : public BaseCameraInput
{
public:
    FlyCameraInput();

    void Init();
    void SetPos(const DirectX::XMFLOAT3& pos) { m_cameraPos = pos; }
    void SetRot(const DirectX::XMFLOAT3& rot) { m_cameraRot = rot; }

    void InitForScene(DirectX::XMVECTOR sceneCentre, float sceneRadius);
    void UpdateCameraFromVars(Camera* camera);
    void UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData);
    void DebugRender(Device* device);

private:
    DirectX::XMFLOAT3   m_cameraPos;
    DirectX::XMFLOAT3   m_cameraRot;

    // create from m_cameraRot
    DirectX::XMFLOAT3   m_cameraLook;
    DirectX::XMFLOAT3   m_cameraRight;
};
