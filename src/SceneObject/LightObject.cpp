#include "stdafx.h"
#include "SceneObject/LightObject.h"

#include "Scene.h"
#include "Device.h"
#include "Camera.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"

LightObject::LightObject(const Light& light)
    :   SceneObject()
    ,   m_light(light)
{
}

LightObject::LightObject(LightObject* cloneSource)
    :   SceneObject(cloneSource)
    ,   m_light(cloneSource->m_light)
{
}

void LightObject::Update(Scene* scene, float dt)
{
    SceneObject::Update(scene, dt);

    scene->AddLightDuringUpdate(&m_light);
}
