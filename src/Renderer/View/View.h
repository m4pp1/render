#pragma once
#include "stdafx.h"
#include "Renderer/Scene/SceneRenderPass.h"

class Device;
class Camera;
class Scene;
class ViewLighting;

class View
{
public:
    View()
        : m_sceneFlags(0)
    {
        m_cameraOffset = DirectX::g_XMZero;
    }

    virtual ~View()
    {
    }

    void SetCameraOffset(DirectX::XMVECTOR cameraOffset) { m_cameraOffset = cameraOffset; }

    void RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const int extraSceneFlags);
    void RenderPass(Device* device, Scene& scene, const SceneRenderPass sceneRenderPass);
    void RenderEnd(Device* device, Scene& scene);

protected:
    virtual Camera* OverrideCamera(Camera* camera) { return camera; }

    int m_sceneFlags;
    DirectX::XMVECTOR m_cameraOffset;
};