#pragma once

#include "stdafx.h"
#include "Renderer/Camera/Inputs/BaseCameraInput.h"

class OrbitCameraInput : public BaseCameraInput
{
public:
    OrbitCameraInput();

    void Init();
    void SetRot(const glm::vec3& rot) { m_cameraRot = rot; }
    void SetZoom(const float zoom) { m_cameraZoom = zoom; }

    void InitForScene(glm::vec3 sceneCentre, float sceneRadius);
    void UpdateCameraFromVars(Camera* camera);
    void UpdateVarsFromInputs(const Input::State& state, Camera* camera, const CommonCameraData& commonData);
    void DebugRender(Device* device);

private:
    glm::vec3           m_cameraPos;
    glm::vec3           m_cameraRot;
    float               m_cameraZoom;
    glm::vec3           m_sceneCentre;
    float               m_sceneRadius;
};
