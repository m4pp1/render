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
    glm::matrix matrix = GetWorldMatrix();

    if (m_light.m_isPoint)
    {
        matrix[3] = glm::vec4(m_light.m_vector, 1);
    }
    else
    {
        matrix[3] = glm::zero<glm::vec4>(); // clear out the translation

        // hack 1: this shouldn't be necessary
        glm::matrix fudgeMatrix = glm::rotate((float)M_PI / 2.0f, glm::vec3(0, 1, 0));
        matrix *= fudgeMatrix;

        assert(m_light.m_worldSpaceDirectional);

        // hack 2: you would think you'd want R2
        glm::vec4 r0(1, 0, 0, 0);
        m_light.m_vector = glm::transform(r0, matrix);
    }
}
