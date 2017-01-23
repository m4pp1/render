#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Light/Light.h"

class LightObject : public SceneObject
{
public:
    LightObject(const Light& light);
    ~LightObject() {}

    // TODO: these should really be 'protected' (same for MeshSceneObject)
    void Update(Scene* scene, float dt);
    void Render(Device* device) {}

    const Light& GetLight() const { return m_light; }

protected:
    LightObject(LightObject* cloneSource);
    virtual SceneObject* CloneSelf() { return new LightObject(this); }

private:
    Light m_light;
};
