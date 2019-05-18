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
    static void Water_GetVars(DirectX::XMMATRIX& landscapeMatrix, Camera** cameraPtr);
    static int RenderTargetFormat; // DeviceRenderTargetFormat

    virtual void RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting);

private:
    Camera* m_camera;
    float m_seaLevel;
    DirectX::XMMATRIX m_landscapeMatrix;
};
