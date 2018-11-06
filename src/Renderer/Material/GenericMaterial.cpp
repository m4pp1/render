#include "stdafx.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Base/Texture/Texture.h"

void GenericMaterialSetup::TextureLoaded(const MaterialTextureSetup& texSetup, const Texture* texture)
{
    if (texSetup.m_materialSlotID == MaterialSlotID_Height0)
    {
        DirectX::XMFLOAT4 heightData;
        heightData.x = 1.0f / texture->GetWidth();
        heightData.y = 1.0f / texture->GetHeight();
        m_genericVert.m_oneOverHeightMapSize = DirectX::XMLoadFloat4(&heightData);
    }
}
