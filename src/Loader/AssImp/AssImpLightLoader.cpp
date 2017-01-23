#include "stdafx.h"
#include "Loader/AssImp/AssImpLightLoader.h"
#include "Loader/AssImp/AssImpLoaderHacks.h"
#include "Loader/AssImp/AssImpHelper.h"
#include "SceneObject/LightObject.h"

#include "contrib/assimp/include/scene.h"

void AddDirLightFromRotation(SceneObject* attachObject, const char* name, const DirectX::XMFLOAT3& dir, int r, int g, int b, float intensity)
{
    DirectX::XMMATRIX mtx = DirectX::XMMatrixRotationRollPitchYaw(
        dir.x / 360.0f * (2.0f * (float)M_PI),
        dir.y / 360.0f * (2.0f * (float)M_PI),
        dir.z / 360.0f * (2.0f * (float)M_PI));
    DirectX::XMVECTOR look = mtx.r[2];

    Light light;

    light.m_isPoint = false;
    DirectX::XMStoreFloat3(&light.m_vector, look);

    light.m_colour.x = ((float)r / 255.0f) * intensity;
    light.m_colour.y = ((float)g / 255.0f) * intensity;
    light.m_colour.z = ((float)b / 255.0f) * intensity;
    light.m_radius = 0;

    LightObject* lightObject = new LightObject(light);
    lightObject->SetName(name);
    attachObject->AddChild(lightObject);
}

aiNode* FindNodeForLight(aiNode* node, const aiString& name)
{
    if (node->mName == name)
        return node;

    aiNode** childBegin = node->mChildren;
    aiNode** childEnd = childBegin + node->mNumChildren;

    for (aiNode** childPtr = childBegin; childPtr < childEnd; ++childPtr)
    {
        aiNode* child = *childPtr;
        aiNode* result = FindNodeForLight(child, name);

        if (result)
            return result;
    }

    return NULL;
}

void AssImpLoadLights(const aiScene* srcScene, SceneObject* attachObject)
{
    DirectX::XMMATRIX fudgeMatrix = DirectX::XMMatrixRotationY((float)M_PI/2.0f);

    for (unsigned int i = 0; i < srcScene->mNumLights; ++i)
    {
        const aiLight* srcLight = srcScene->mLights[i];

        const aiNode* srcNode = FindNodeForLight(srcScene->mRootNode, srcLight->mName);
        assert(srcNode);

        DirectX::XMMATRIX matrix = AssImpGetNodeWorldMatrix(srcNode);

        Light dstLight;
        bool valid = false;

        #if 0
        if (i != 2)
            continue;
        #endif

        DirectX::XMFLOAT3 colour(
            srcLight->mColorDiffuse.r,
            srcLight->mColorDiffuse.g,
            srcLight->mColorDiffuse.b);
        DirectX::XMVECTOR colourVec = DirectX::XMLoadFloat3(&colour);
        colourVec = DirectX::XMVector3Normalize(colourVec);
        DirectX::XMStoreFloat3(&dstLight.m_colour, colourVec);

        dstLight.SetName(srcLight->mName.C_Str());

        switch (srcLight->mType)
        {
        case aiLightSource_DIRECTIONAL:
            {
                matrix.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

                DirectX::XMVECTOR vec = DirectX::g_XMIdentityR0; // you would think you'd want R2
                vec = DirectX::XMVector3TransformCoord(vec, matrix);
                vec = DirectX::XMVector3TransformCoord(vec, fudgeMatrix);

                DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&dstLight.m_vector, vec);

                dstLight.m_isPoint = false;
                dstLight.m_worldSpaceDirectional = true;
                valid = true;
            }
            break;

        case aiLightSource_POINT:
            {
                DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(
                    srcLight->mPosition.x,
                    srcLight->mPosition.y,
                    srcLight->mPosition.z));
                vec = DirectX::XMVector3TransformCoord(vec, matrix);

                DirectX::XMStoreFloat3((DirectX::XMFLOAT3*)&dstLight.m_vector, vec);

                // TODO: if it has constant_attenuation, then it's really a directional light
                // with an infinite radius
                dstLight.m_radius = 1000.0f;

                dstLight.m_isPoint = true;
                valid = true;
            }
        break;

        default:
            valid = false;
            break;
        }

        if (valid)
        {
            LightObject* lightObject = new LightObject(dstLight);
            lightObject->SetName(srcLight->mName.C_Str());

            if (dstLight.m_isPoint == false)
            {
                DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&dstLight.m_vector);

                pos = DirectX::XMVector3Normalize(pos);

                // then rescale
                float scale = 30.0f;
                DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
                pos = DirectX::XMVector3TransformCoord(pos, scaleMatrix);
                
                matrix = DirectX::XMMatrixTranslationFromVector(pos);

                lightObject->SetLocalMatrix(matrix);
            }

            attachObject->AddChild(lightObject);
        }
    }

    /*if (AssImpLoaderHack_Get() == LadyBirdMissingCubeMap)
    {
        AddDirLightFromRotation(attachObject, "shit-BackLight", DirectX::XMFLOAT3(-148.2f, -36.54f, 98.42f), 0x77, 0x99, 0xb6, 0.5f * 0.75f);
        AddDirLightFromRotation(attachObject, "shit-FillLight", DirectX::XMFLOAT3(-90.0f, 50.878f, -50.878f), 0xe5, 0xd4, 0xb4, 0.5f * 0.85f);
        AddDirLightFromRotation(attachObject, "shit-KeyLight", DirectX::XMFLOAT3(-51.577f, -31.859f, 15.703f), 0xff, 0xfb, 0xf4, 0.5f * 1.0f);
    }*/
}
