#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "Maths/Bounds.h"
#include "RenderAPI/Core/Light/Light.h"

class Device;
class Frustum;
class ResourceParams;
class SceneRenderer;
class LightingConfig;
class ViewLighting;

class Scene
{
public:
    Scene(SceneRenderer* renderer);
    ~Scene();

    SceneObject* Import(const char* filename, const ResourceParams& params);
    void AddObject(SceneObject* object);
    void RemoveObject(SceneObject* object);

    void Update(float dt);

    void ApplySceneLightsToViewLighting(const LightingConfig& lightingConfig, ViewLighting& viewLighting);

    void RenderBegin(Device* device, const int sceneFlags);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const;
    static const int GetSceneFlags() { return sm_sceneFlags; }
    void RenderEnd(Device* device);

    Bounds CalcBounds() const;

    void AddLightDuringUpdate(Light* light) { m_gatheredLights.push_back(light); } // for LightObject::Update()

private:
    SceneObject* m_root;
    static int sm_sceneFlags;

    const size_t SmoothFrames = 32;
    std::vector<float> m_recentDT;

    std::vector<Light*> m_gatheredLights;
    SceneRenderer* m_sceneRenderer;
};