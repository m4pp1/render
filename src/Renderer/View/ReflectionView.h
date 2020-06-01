#pragma once
#include "stdafx.h"
#include "Renderer/View/View.h"

class Device;
class Landscape;
class LightingConfig;
class PostProcess;
class RenderPass;

class ReflectionView : public View
{
public:
    ReflectionView(Device* device, const LightingConfig& lightingConfig);
    virtual ~ReflectionView();

    void UpdateCameraFrom(Camera* defaultCamera);

    static void Landscape_SetVars(float seaLevel, const glm::matrix& landscapeMatrix);
    static void Water_GetReflectionMatrix(Device* device, glm::matrix& reflectionMatrix);

protected:
    Camera* OverrideCamera(Camera* camera) { return m_camera; }

private:
    Camera* m_camera;
    float m_seaLevel;
    glm::matrix m_landscapeMatrix;
};
