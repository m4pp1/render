#pragma once
#include "stdafx.h"
#include "Renderer/SceneObject/SceneObject.h"
#include "Maths/Bounds.h"
#include "RenderAPI/Core/Light/Light.h"

class Device;
class Frustum;
class ResourceParams;
class SceneRenderer;

class Scene
{
public:
    Scene(SceneRenderer* renderer);
    ~Scene();

    SceneObject* Import(const char* filename, const ResourceParams& params);
    void AddObject(SceneObject* object);
    void RemoveObject(SceneObject* object);

    void Update(float dt);

    void RenderBegin(Device* device);
    void RenderPass(Device* device, const SceneRenderPass sceneRenderPass) const;
    void RenderEnd(Device* device);

    Bounds CalcBounds() const;

    void AddLightDuringUpdate(Light* light) { m_gatheredLights.push_back(light); } // for LightObject::Update()

private:
    void SetSceneLights(Device* device);

    SceneObject* m_root;

    const size_t SmoothFrames = 32;
    std::vector<float> m_recentDT;

    std::vector<Light*> m_gatheredLights;
    SceneRenderer* m_sceneRenderer;
};