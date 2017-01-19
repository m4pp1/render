#include "stdafx.h"
#include "SceneObject/LightObject.h"
#include "Scene.h"

LightObject::LightObject(const Light& light)
    :   SceneObject()
    ,   m_light(light)
{
    // TODO: something here with markers
    //DirectX::XMMATRIX mtx = DirectX::XMMatrixTranslationFromVector()
    //SetLocalMatrix
}

LightObject::LightObject(LightObject* cloneSource)
    :   SceneObject(cloneSource)
    ,   m_light(cloneSource->m_light)
{
}

void LightObject::Update(Scene* scene, float dt)
{
    scene->AddLightDuringUpdate(&m_light);
}
