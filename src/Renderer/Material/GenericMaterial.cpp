#include "stdafx.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Base/Texture/Texture.h"

const char* GetGenericMaterialSlotName(const GenericMaterialSlotID ID)
{
    switch (ID)
    {
    case GenericMaterialSlotID_Diffuse0:        return "g_diffuseTexture";
    case GenericMaterialSlotID_Normal0:         return "g_normalTexture";
    case GenericMaterialSlotID_Specular0:       return "g_specularTexture";
    case GenericMaterialSlotID_Height0:         return "g_heightTexture";
    case GenericMaterialSlotID_Reflect0:        return "g_reflectTexture";
    case GenericMaterialSlotID_DetailNormal0:   return "g_detailNormal0Texture";
    case GenericMaterialSlotID_DetailNormal1:   return "g_detailNormal1Texture";
    case GenericMaterialSlotID_DetailNormal2:   return "g_detailNormal2Texture";
    case GenericMaterialSlotID_Mask:            return "g_maskTexture";
    }
    assert(false);
    return nullptr;
}

const char* GetSlotDefine(const GenericMaterialSlotID ID)
{
    switch (ID)
    {
        case GenericMaterialSlotID_Diffuse0:        return "DIFFUSE_TEXTURE";
        case GenericMaterialSlotID_Normal0:         return "NORMAL_TEXTURE";
        case GenericMaterialSlotID_Specular0:       return "SPECULAR_TEXTURE";
        case GenericMaterialSlotID_Height0:         return "HEIGHTMAP_TEXTURE";
        case GenericMaterialSlotID_Reflect0:        return "REFLECT_TEXTURE";
        case GenericMaterialSlotID_DetailNormal0:   return "DETAIL_NORMAL_TEXTURE_0";
        case GenericMaterialSlotID_DetailNormal1:   return "DETAIL_NORMAL_TEXTURE_1";
        case GenericMaterialSlotID_DetailNormal2:   return "DETAIL_NORMAL_TEXTURE_2";
        case GenericMaterialSlotID_Mask:            return "MASK_TEXTURE";
    }
    assert(false);
    return nullptr;
}

void AddTextureDefines(const char* name, const unsigned int uvChannel, ShaderDefineVector& defines)
{
    defines.push_back(ShaderDefine(name, "1"));

    {
        char coordName[64];
        char coordValue[64];

        sprintf_s(coordName, "%s_TEXCOORD", name);
        sprintf_s(coordValue, "Input.vTexCoord%d", uvChannel);
        defines.push_back(ShaderDefine(coordName, coordValue));
    }

    {
        char usedText[64];
        sprintf_s(usedText, "HAS_UV_CHANNEL_%d", uvChannel);
        defines.push_back(ShaderDefine(usedText, "1"));
    }
}

void GenericMaterialSetup::TextureLoaded(const MaterialTextureSetup& textureSetup)
{
    const GenericMaterialSlotID slotID = (GenericMaterialSlotID)textureSetup.m_materialSlotID;
    Texture* texture = textureSetup.m_existingTexture;

    const char* define = GetSlotDefine(slotID);
    unsigned int uvChannel = textureSetup.m_uvChannel;

    AddTextureDefines(define, uvChannel, m_defines[ShaderType_Vert]);
    AddTextureDefines(define, uvChannel, m_defines[ShaderType_Frag]);

    switch (slotID)
    {
    case GenericMaterialSlotID_Diffuse0:
    case GenericMaterialSlotID_Specular0:
        // no extra setup necessary
        break;

    case GenericMaterialSlotID_Normal0:
        if (texture->GetFlags() & Texture::Flag_SNORM)
            AddDefine(ShaderType_Frag, ShaderDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1"));
        break;

    case GenericMaterialSlotID_DetailNormal0:
    case GenericMaterialSlotID_DetailNormal1:
    case GenericMaterialSlotID_DetailNormal2:
        // don't forget to set pixel shader detail vars
        break;

    case GenericMaterialSlotID_Height0:
    {
        DirectX::XMFLOAT4 heightData;
        heightData.x = 1.0f / texture->GetWidth();
        heightData.y = 1.0f / texture->GetHeight();
        m_genericVert.m_oneOverHeightMapSize = DirectX::XMLoadFloat4(&heightData);
    }
    break;

    case GenericMaterialSlotID_Reflect0:
        assert(textureSetup.m_isCubeMap);
        break;

    case GenericMaterialSlotID_Mask:
        if (m_useMaskAsTransparency)
            AddDefine(ShaderType_Frag, ShaderDefine("MASK_USE_AS_TRANSPARENCY", "1"));
        break;

    default:
        assert(0);
        break;
    }
}
