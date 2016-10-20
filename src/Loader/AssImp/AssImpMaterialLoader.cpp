#include "stdafx.h"
#include "Material/MaterialManager.h"
#include "Material/MaterialSetup.h"

#include "contrib/assimp/include/material.h"

Material* AssImpLoadMaterial(aiMaterial* data)
{
    aiString name;
    aiReturn result = aiGetMaterialString(data, AI_MATKEY_NAME, &name);
    //assert(result == aiReturn_SUCCESS); << TODO: we don't always have a name. we need something unique :(

    MaterialSetup materialSetup;
    materialSetup.m_name = std::string(name.C_Str());

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_DIFFUSE); ++t)
    {
        aiString path;
        aiTextureMapping mapping = aiTextureMapping_UV;
        unsigned int texCoordIndex = 0;
        float blend = 1.0f;
        union { aiTextureOp op; UINT64 fudge; } textureOp; // these enums aren't properly padded to 64bit. without this, we corrupt the stack
        union { aiTextureMapMode mode; UINT64 fudge; } mapMode;
        textureOp.op = aiTextureOp_Multiply;
        mapMode.mode = aiTextureMapMode_Wrap;

        result = data->GetTexture(aiTextureType_DIFFUSE, t, &path, &mapping, &texCoordIndex, &blend, /*&op, &mode*/&textureOp.op, &mapMode.mode);
        assert(result == aiReturn_SUCCESS);
        assert(mapping == aiTextureMapping_UV);
        //TEMP_REMOVE:assert(texCoordIndex == 0);

        TextureSetup textureSetup;
        textureSetup.m_path = path.C_Str();

        TextureSamplerSetup::Addressing addressing = TextureSamplerSetup::num_Addressing;
        switch (mapMode.mode)
        {
        case aiTextureMapMode_Wrap:     addressing = TextureSamplerSetup::Addressing_Wrap;      break;
        case aiTextureMapMode_Clamp:    addressing = TextureSamplerSetup::Addressing_Clamp;     break;
        case aiTextureMapMode_Mirror:   addressing = TextureSamplerSetup::Addressing_Mirror;    break;
        default:                        assert(0);                                              break;
        }

        textureSetup.m_sampler.m_uAddressing = addressing;
        textureSetup.m_sampler.m_vAddressing = addressing;

        materialSetup.m_texture.push_back(textureSetup);
    }

    aiColor3D diffuseColour;
    if (data->Get(AI_MATKEY_COLOR_DIFFUSE, diffuseColour) == aiReturn_SUCCESS)
    {
        materialSetup.m_hasDiffuseColour = true;
        materialSetup.m_diffuseColour.x = diffuseColour.r;
        materialSetup.m_diffuseColour.y = diffuseColour.g;
        materialSetup.m_diffuseColour.z = diffuseColour.b;
        materialSetup.m_diffuseColour.w = 1.0f;
    }

    return MaterialManager::Load(materialSetup);
}
