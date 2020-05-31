#include "stdafx.h"
#include "Renderer/Scene/Object/LightSceneObject.h"
#include "Renderer/Scene/Scene.h"

LightSceneObject::LightSceneObject(const Light& light)
    :   SceneObject()
    ,   m_light(light)
{
}

LightSceneObject::LightSceneObject(LightSceneObject* cloneSource)
    :   SceneObject(cloneSource)
    ,   m_light(cloneSource->m_light)
{
}

void LightSceneObject::Update(Scene* scene, float dt)
{
    SceneObject::Update(scene, dt);

    SetLightVector();

    scene->AddLightDuringUpdate(&m_light);
}

void LightSceneObject::SetLightVector()
{
    DirectX::XMMATRIX matrix = GetWorldMatrix();

    if (m_light.m_isPoint)
    {
        m_light.m_vector = (glm::vec3&)matrix.r[3]; // TODO: fix filthy cast
    }
    else
    {
        matrix.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

        // hack 1: this shouldn't be necessary
        DirectX::XMMATRIX fudgeMatrix = DirectX::XMMatrixRotationY((float)M_PI / 2.0f);
        matrix *= fudgeMatrix;

        assert(m_light.m_worldSpaceDirectional);

        // hack 2: you would think you'd want R2
        DirectX::XMVECTOR vec = DirectX::XMVector3TransformCoord(DirectX::g_XMIdentityR0, matrix);

        m_light.m_vector = (glm::vec3&)vec; // TODO: fix filthy cast
    }
}
