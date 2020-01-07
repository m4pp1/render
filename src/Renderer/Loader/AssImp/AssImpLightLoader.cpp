#include "stdafx.h"
#include "Renderer/Loader/AssImp/AssImpLightLoader.h"
#include "Renderer/Loader/AssImp/AssImpLoaderHacks.h"
#include "Renderer/Loader/AssImp/AssImpHelper.h"
#include "Renderer/Scene/Object/LightSceneObject.h"

#include "contrib/assimp/include/scene.h"

const aiLight* FindLightInScene(const aiScene* srcScene, const aiString& name)
{
    for (unsigned int i = 0; i < srcScene->mNumLights; ++i)
    {
        const aiLight* srcLight = srcScene->mLights[i];

        if (srcLight->mName == name)
        {
            return srcLight;
        }
    }

    return NULL;
}

SceneObject* CreateLight(const aiNode* srcNode, const aiLight* srcLight)
{
    Light dstLight;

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
        dstLight.m_isPoint = false;
        dstLight.m_worldSpaceDirectional = true;
        break;

    case aiLightSource_POINT:
        dstLight.m_isPoint = true;

        // TODO: if it has constant_attenuation, then it's really a directional light
        // with an infinite radius
        dstLight.m_radius = 1000.0f;
        break;
    default:
        assert(false); // invalid type
        break;
    }

    // nb. do not attempt to set dstLight.mVector yet, we'll do this in LightSceneObject::Update()

    return new LightSceneObject(dstLight);
}
