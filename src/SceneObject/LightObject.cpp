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

    SetLightVector();

    scene->AddLightDuringUpdate(&m_light);
}

void LightObject::SetLightVector()
{
    DirectX::XMMATRIX matrix = GetWorldMatrix();

    if (m_light.m_isPoint)
    {
        DirectX::XMStoreFloat3(&m_light.m_vector, matrix.r[3]);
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

        DirectX::XMStoreFloat3(&m_light.m_vector, vec);
    }
}
