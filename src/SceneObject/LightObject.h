#pragma once
#include "stdafx.h"
#include "SceneObject/SceneObject.h"
#include "Light/Light.h"

class LightObject : public SceneObject
{
public:
    LightObject(const Light& light);
    ~LightObject() {}

    const Light& GetLight() const { return m_light; }

protected:
    LightObject(LightObject* cloneSource);
    virtual SceneObject* CloneSelf() { return new LightObject(this); }

    void Update(Scene* scene, float dt);
    void Render(Device* device) {}

private:
    void SetLightVector();

    Light m_light;
};
