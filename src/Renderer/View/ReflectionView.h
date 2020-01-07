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

    static void Landscape_SetVars(float seaLevel, const DirectX::XMMATRIX& landscapeMatrix);
    static void Water_GetReflectionMatrix(Device* device, DirectX::XMMATRIX& reflectionMatrix);

protected:
    Camera* OverrideCamera(Camera* camera) { return m_camera; }

private:
    Camera* m_camera;
    float m_seaLevel;
    DirectX::XMMATRIX m_landscapeMatrix;
};
