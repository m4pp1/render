#include "stdafx.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Base/Texture/Texture.h"

void GenericMaterialSetup::TextureLoaded(const MaterialTextureSetup& textureSetup, const Texture* texture)
{
    const GenericMaterialSlotID slotID = (GenericMaterialSlotID)textureSetup.m_materialSlotID;

    switch (slotID)
    {
    case MaterialSlotID_Diffuse0:
    case MaterialSlotID_Specular0:
        // no extra setup necessary
        break;

    case MaterialSlotID_Normal0:
        if (texture->GetFlags() & Texture::Flag_SNORM)
            m_fragDefines.push_back(ShaderDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1"));
        break;

    case MaterialSlotID_DetailNormal0:
    case MaterialSlotID_DetailNormal1:
    case MaterialSlotID_DetailNormal2:
        // don't forget to set pixel shader detail vars
        break;

    case MaterialSlotID_Height0:
    {
        DirectX::XMFLOAT4 heightData;
        heightData.x = 1.0f / texture->GetWidth();
        heightData.y = 1.0f / texture->GetHeight();
        m_genericVert.m_oneOverHeightMapSize = DirectX::XMLoadFloat4(&heightData);
    }
    break;

    case MaterialSlotID_Reflect0:
        assert(textureSetup.m_isCubeMap);
        break;

    default:
        assert(0);
        break;
    }
}
