#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Light/Light.h"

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
    bool Render(Device* device, const DirectX::XMMATRIX& worldMatrix, const int sceneRenderPass) { return true; }

private:
    void SetLightVector();

    Light m_light;
};
