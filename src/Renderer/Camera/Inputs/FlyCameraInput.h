#pragma once
#include "stdafx.h"
#include "Renderer/Camera/Inputs/BaseCameraInput.h"

class FlyCameraInput : public BaseCameraInput
{
public:
    FlyCameraInput();

    void Init();
    void SetPos(const glm::vec3& pos) { m_cameraPos = pos; }
    void SetRot(const glm::vec3& rot) { m_cameraRot = rot; }

    void InitForScene(glm::vec3 sceneCentre, float sceneRadius);
    void UpdateCameraFromVars(Camera* camera);
    void UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData);
    void DebugRender(Device* device);

private:
    glm::vec3           m_cameraPos;
    glm::vec3           m_cameraRot;

    // create from m_cameraRot
    glm::vec3           m_cameraLook;
    glm::vec3           m_cameraRight;
};
