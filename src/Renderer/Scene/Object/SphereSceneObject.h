#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"

#if 0
class UnitSphere;

class SphereSceneObject : public SceneObject
{
public:
    SphereSceneObject(Device* device, const glm::vec4& colour, const float scale, const bool inSkyBoxPass);
    ~SphereSceneObject();

    // cruft
    void SetPos(const glm::vec3& pos);

protected:
#if 0 // TODO: clone properly
    SphereSceneObject(SphereSceneObject* cloneSource);
    virtual SceneObject* CloneSelf() override { return new SphereSceneObject(this); }
#endif

    void Update(Scene* scene, float dt) override {}
    void Render(Device* device, const ObjectRenderData& objectRenderData, const SceneRenderPass sceneRenderPass) const override;

private:
    UnitSphere* m_unitSphere;
    float m_scale;
};
#endif