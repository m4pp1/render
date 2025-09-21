#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "RenderAPI/Core/Light/Light.h"

class LightSceneObject : public SceneObject
{
public:
    friend class SceneObject;
    struct Setup : SceneObject::Setup
    {
        Light light;
    };
    ~LightSceneObject() {}

    typedef SceneObject Super;
    static const SceneObjectType Type = 'LGHT';
    bool IsA(SceneObjectType type) const override { return type == Type || Super::IsA(type); }

    const Light& GetLight() const { return m_light; }

protected:
    LightSceneObject(const Setup& setup);
    LightSceneObject(LightSceneObject* cloneSource);
    virtual SceneObject* CloneSelf() override { return new LightSceneObject(this); }

    void Update(Scene* scene, float dt) override;
    #if 0 // old code, possibly was intented to be updated to 'const ObjectRenderData& data' and mark method as override?
    void Render(Device* device, const glm::matrix& worldMatrix, const SceneRenderPass sceneRenderPass) {}
    #endif

private:
    void SetLightVector();

    Light m_light;
};
