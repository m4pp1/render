#include "stdafx.h"
#include "SceneObject/LightObject.h"

#include "Scene.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"

LightObject::LightObject(const Light& light)
    :   SceneObject()
    ,   m_light(light)
{
    // TODO: dir lights also
    DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&m_light.m_vector);
    DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(pos);

    SetLocalMatrix(matrix);
}

LightObject::LightObject(LightObject* cloneSource)
    :   SceneObject(cloneSource)
    ,   m_light(cloneSource->m_light)
{
}

void LightObject::Update(Scene* scene, float dt)
{
    SceneObject::Update(scene, dt);

    //if (m_light.m_isPoint)
    {
        Locators::Queue(GetLocalMatrix());
        Text::Render3D(GetName().c_str(), GetLocalMatrix().r[3], DirectX::XMFLOAT4(1, 1, 1, 1));
    }

    scene->AddLightDuringUpdate(&m_light);
}
