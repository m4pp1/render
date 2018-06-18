#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Maths/Bounds.h"
#include "Light/Light.h"

class Device;
class Frustum;
class ResourceParams;
struct ScenePassGatherData;
struct SceneGatherData;

class Scene
{
public:
    Scene();
    ~Scene();

    SceneObject* Import(const char* filename, const ResourceParams& params);
    void AddObject(SceneObject* object);
    void RemoveObject(SceneObject* object);

    void Update(float dt);
    void Render(Device* device);

    Bounds CalcBounds() const;

    void AddLightDuringUpdate(Light* light) { m_gatheredLights.push_back(light); } // for LightObject::Update()

private:
    void SetSceneLights(Device* device);
    void Gather(Camera* camera, Frustum* frustum, SceneGatherData& gatherData) const;
    void RenderPass(Device* device, const ScenePassGatherData& gatherData, const SceneRenderPass sceneRenderPass) const;

    SceneObject* m_root;

    const size_t SmoothFrames = 32;
    std::vector<float> m_recentDT;

    std::vector<Light*> m_gatheredLights;
};