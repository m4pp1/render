#pragma once
#include "stdafx.h"
#include "Renderer/Scene/Object/SceneObject.h"
#include "RenderAPI/Core/Light/Light.h"

class LightSceneObject : public SceneObject
{
public:
    LightSceneObject(const Light& light);
    ~LightSceneObject() {}

    const Light& GetLight() const { return m_light; }

protected:
    LightSceneObject(LightSceneObject* cloneSource);
    virtual SceneObject* CloneSelf() { return new LightSceneObject(this); }

    void Update(Scene* scene, float dt);
    void Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const SceneRenderPass sceneRenderPass) {}

private:
    void SetLightVector();

    Light m_light;
};
