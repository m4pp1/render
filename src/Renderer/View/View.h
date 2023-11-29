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
        m_cameraOffset = glm::vec3(0);
    }

    virtual ~View()
    {
    }

    void SetCameraOffset(const glm::vec3& cameraOffset) { m_cameraOffset = cameraOffset; }

    void RenderBegin(Device* device, Scene& scene, Camera* camera, const ViewLighting* viewLighting, const int extraSceneFlags, const bool runInitables, const int sceneRenderPassCullMask);
    void RenderPass(Device* device, Scene& scene, const SceneRenderPass sceneRenderPass);
    void RenderEnd(Device* device, Scene& scene);

protected:
    virtual Camera* OverrideCamera(Camera* camera) { return camera; }

    int m_sceneFlags;
    glm::vec3 m_cameraOffset;
};