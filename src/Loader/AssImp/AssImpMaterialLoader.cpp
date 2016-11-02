#include "stdafx.h"
#include "Material/MaterialManager.h"
#include "Material/MaterialSetup.h"
#include "DebugUtil/Log.h"
#include "Device.h" // purely for TANGENT_SPACE_LIGHTING debug

#include "contrib/assimp/include/material.h"

void PopulateTextureSetup(TextureSetup& textureSetup, aiMaterial* materialData, const aiTextureType textureType, const unsigned int textureIndex)
{
    aiString path;
    aiTextureMapping mapping = aiTextureMapping_UV;
    unsigned int texCoordIndex = 0;
    float blend = 1.0f;
    union { aiTextureOp op; UINT64 fudge; } textureOp; // these enums aren't properly padded to 64bit. without this, we corrupt the stack
    union { aiTextureMapMode mode; UINT64 fudge; } mapMode;
    textureOp.op = aiTextureOp_Multiply;
    mapMode.mode = aiTextureMapMode_Wrap;

    aiReturn result = materialData->GetTexture(textureType, textureIndex, &path, &mapping, &texCoordIndex, &blend, /*&op, &mode*/&textureOp.op, &mapMode.mode);
    assert(result == aiReturn_SUCCESS);
    assert(mapping == aiTextureMapping_UV);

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

    //TEMP_REMOVE:assert(texCoordIndex == 0);
    textureSetup.m_uvSource = texCoordIndex;
}

Material* AssImpLoadMaterial(aiMaterial* data, const std::string& name)
{
    MaterialSetup materialSetup;
    materialSetup.m_name = name;

    // *some* materials specify a name
    aiString materialName;
    if (data->Get(AI_MATKEY_NAME, materialName) == aiReturn_SUCCESS)
    {
        materialSetup.m_name = materialName.C_Str();
    }

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_DIFFUSE); ++t)
    {
        TextureSetup textureSetup;
        PopulateTextureSetup(textureSetup, data, aiTextureType_DIFFUSE, t);
        textureSetup.m_textureType = TextureType_Diffuse;

        materialSetup.m_texture.push_back(textureSetup);
    }

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_SPECULAR); ++t)
    {
        TextureSetup textureSetup;
        PopulateTextureSetup(textureSetup, data, aiTextureType_SPECULAR, t);

        #if 0 // hack for ladybug.dae (the fbx recognises HEIGHT correctly)
        char name[512];
        strcpy_s(name, textureSetup.m_path.c_str());
        char* ext = strrchr(name, '.');
        if (ext)
        {
            *ext = 0;
            if (strlen(name) > 4 && !strcmp(name + strlen(name) - 4, "bump"))
            {
                textureSetup.m_textureType = TextureType_Height;
            }
        }
        #endif

        if (textureSetup.m_textureType == TextureType_Height)
            materialSetup.m_texture.push_back(textureSetup);
    }

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_HEIGHT); ++t)
    {
        TextureSetup textureSetup;
        PopulateTextureSetup(textureSetup, data, aiTextureType_HEIGHT, t);
        textureSetup.m_textureType = TextureType_Height;

        materialSetup.m_texture.push_back(textureSetup);
    }

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_NORMALS); ++t)
    {
        TextureSetup textureSetup;
        PopulateTextureSetup(textureSetup, data, aiTextureType_NORMALS, t);
        textureSetup.m_textureType = TextureType_Normal;

        materialSetup.m_texture.push_back(textureSetup);
    }

    for (unsigned int t = 0; t < data->GetTextureCount(aiTextureType_SPECULAR); ++t)
    {
        TextureSetup textureSetup;
        PopulateTextureSetup(textureSetup, data, aiTextureType_SPECULAR, t);
        textureSetup.m_textureType = TextureType_Specular;

        materialSetup.m_texture.push_back(textureSetup);
    }

    for (unsigned int tt = 0; tt < aiTextureType_UNKNOWN; ++tt)
    {
        aiTextureType texType = (aiTextureType)tt;
        int num = data->GetTextureCount(texType);
        switch (texType)
        {
        case aiTextureType_NONE:
        case aiTextureType_DIFFUSE:
        case aiTextureType_HEIGHT:
            break;
        default:
            if (num)
            {
                Log("%s: material ignored texture type %d\n", name.c_str(), texType);
                for (unsigned int t = 0; t < data->GetTextureCount(texType); ++t)
                {
                    TextureSetup textureSetup;
                    PopulateTextureSetup(textureSetup, data, texType, t);
                    Log("- %s\n", textureSetup.m_path.c_str());
                }
            }
        }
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

    aiColor3D specularColour;
    if (data->Get(AI_MATKEY_COLOR_SPECULAR, specularColour) == aiReturn_SUCCESS)
    {
        materialSetup.m_hasSpecularColour = true;
        materialSetup.m_specularColour.x = specularColour.r;
        materialSetup.m_specularColour.y = specularColour.g;
        materialSetup.m_specularColour.z = specularColour.b;
        materialSetup.m_specularColour.w = 1.0f;

        float shininessStrength;
        if (data->Get(AI_MATKEY_SHININESS, shininessStrength) == aiReturn_SUCCESS)
        {
            #if defined(TANGENT_SPACE_LIGHTING) && 0 // seems to want really low numbers
            materialSetup.m_specularColour.w = 0.7f; // the lower the number, the quicker we go to white
            #else
            materialSetup.m_specularColour.w = shininessStrength; // the lower the number, the quicker we go to white
            #endif
        }

        // not really sure about this. when absent, specularColour is fine
        // when present it seems far lower (eg. 0.001568 vs 0.4) so try introducing a boost
        // the "percent" is based on: #define AI_MATKEY_SHININESS_STRENGTH "$mat.shinpercent",0,0
        // (addendum: seems fine. it overbrights like it's supposed to)
        float shininessPercent;
        if (data->Get(AI_MATKEY_SHININESS_STRENGTH, shininessPercent) == aiReturn_SUCCESS)
        {
            float multiplier = (shininessPercent);
            materialSetup.m_specularColour.x *= multiplier;
            materialSetup.m_specularColour.y *= multiplier;
            materialSetup.m_specularColour.z *= multiplier;
        }
    }

    return MaterialManager::Load(materialSetup);
}
