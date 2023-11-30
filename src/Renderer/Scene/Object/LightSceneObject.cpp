#include "stdafx.h"
#include "Renderer/Scene/Object/LightSceneObject.h"
#include "Renderer/Scene/Scene.h"

LightSceneObject::LightSceneObject(const Setup& setup)
    :   SceneObject(setup)
    ,   m_light(setup.light)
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
        m_light.m_vector = matrix[3];
    }
    else
    {
        #ifdef GLM_NEW_FUNCS
        #else
        glm::matrix_clear_translation(matrix);
        #endif

        // hack 1: this shouldn't be necessary
        glm::matrix fudgeMatrix = glm::rotate((float)M_PI / 2.0f, glm::vec3(0, 1, 0));
        matrix *= fudgeMatrix;

        assert(m_light.m_worldSpaceDirectional);

        // hack 2: you would think you'd want R2
        glm::vec4 r0(1, 0, 0, 0);
        #ifdef GLM_NEW_FUNCS
        m_light.m_vector = glm::transformNormal(r0, matrix);

        {
            #ifdef GLM_NEW_FUNCS_VALIDATE // validation (remember: few scenes use this, eg. ladybug)
            matrix = GetWorldMatrix();
            glm::matrix_clear_translation(matrix);
            matrix *= fudgeMatrix;
            glm::vec3 check = glm::transformNormal(r0, matrix);
            glm::AssertVectorsMatch(m_light.m_vector, check);
            #endif
        }
        #else
        m_light.m_vector = glm::transform(r0, matrix);
        #endif
    }
}
