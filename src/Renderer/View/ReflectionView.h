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
    static void Water_GetVars(DirectX::XMMATRIX& landscapeMatrix, Camera** cameraPtr, Texture** reflectionTexture);
    static int RenderTargetFormat; // DeviceRenderTargetFormat

    virtual void Render(Device* device, Camera* defaultCamera, Scene& scene, const ViewLighting& viewLighting);

private:
    //RenderPass* m_renderPass;

    DeferredLighting* m_deferredLighting;
    Texture* m_renderTarget;
    Texture* m_depthStencil;
    Camera* m_camera;

    Texture* m_blurRenderTarget;
    PostProcess* m_antiAlias;

    float m_seaLevel;
    DirectX::XMMATRIX m_landscapeMatrix;
};
