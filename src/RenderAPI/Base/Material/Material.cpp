#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Device.h"

/*
RasteriserState*    Material::m_rasteriserStates[num_ROP][num_CullMode];
BlendState*         Material::m_blendStates[2];
*/

void Material::StaticInit(Device* device)
{
/*
    for (int cull = 0; cull < num_CullMode; ++cull)
    {
        RasteriserStateSetup rasteriserStateSetup;
        char resName[64];

        sprintf_s(resName, "Material-CullMode%d-Default", cull);
        rasteriserStateSetup.m_cullMode = (CullMode)cull;
        m_rasteriserStates[ROP_Default][cull] = device->CreateRasteriserState(ResourceName(resName), rasteriserStateSetup);

        #ifdef MATERIAL_CREATE_DEBUG_ROP
        sprintf_s(resName, "Material-CullMode%d-Wireframe", cull);
        rasteriserStateSetup.m_wireframe = true;
        m_rasteriserStates[ROP_Debug][cull] = device->CreateRasteriserState(ResourceName(resName), rasteriserStateSetup);
        #endif
    }

    BlendStateSetup blendStateSetup;
    m_blendStates[Blend_Default] = device->CreateBlendState(ResourceName("Material-BlendState0"), blendStateSetup);

    blendStateSetup.AlphaBlend = true;
    m_blendStates[Blend_Alpha] = device->CreateBlendState(ResourceName("Material-BlendState1"), blendStateSetup);
*/
}

void Material::StaticDone()
{
/*
    for (int cull = 0; cull < num_CullMode; ++cull)
        for (unsigned int rop = 0; rop < num_ROP; ++rop)
            delete m_rasteriserStates[rop][cull];

    for (int i = 0; i < num_Blend; ++i)
        delete m_blendStates[i];
*/
}

Material::Material(const MaterialSetup& setup)
    :   m_name(setup.m_name)
    ,   m_refCount(1)
	,	m_sceneRenderPass(setup.m_sceneRenderPass)
/*
    ,   m_blendState(setup.m_forceTransparent ? Blend_Alpha : Blend_Default)
*/
{
/*
    Device* device = Device::Get();

    std::string vbName(setup.m_name);
    vbName.append("VB");
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName(vbName), NULL, sizeof(VertexConstantBufferData), true);

    std::string pbName(setup.m_name);
    pbName.append("PB");
    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName(pbName), NULL, sizeof(PixelConstantBufferData), true);

    m_pixelConstantBufferCache.m_matSpecularColourShininess = DirectX::XMFLOAT4(0, 0, 0, Device::s_specPowerRangeMin); <<<<<<<<<<<<<<<<<<
*/

	// TODO: this is very stub, we only scan frag textures
    int maxMaterialSlotID = -1;
    for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
        maxMaterialSlotID = std::max(maxMaterialSlotID, (int)iter->m_materialSlotID);

    if (maxMaterialSlotID != -1)
    {
        m_materialSlotToUVChannel.resize(maxMaterialSlotID + 1);
        for (std::vector<int>::iterator iter = m_materialSlotToUVChannel.begin(); iter != m_materialSlotToUVChannel.end(); ++iter)
            *iter = -1;

        for (std::vector<MaterialTextureSetup>::const_iterator iter = setup.m_fragTextures.begin(); iter != setup.m_fragTextures.end(); ++iter)
            m_materialSlotToUVChannel[iter->m_materialSlotID] = iter->m_uvSource;
    }
}

Material::~Material()
{
    /*delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;*/
}

// potentially we could move this code to the ctor if we can rearrange derived classes
void Material::SetTextures(MaterialSetup& materialSetup, const std::vector<ResolvedTexture>* shaderTextures)
{
    for (size_t i = 0; i < num_ShaderType; ++i)
    {
        m_textures[i].resize(shaderTextures[i].size());

        for (const ResolvedTexture& resolvedTexture : shaderTextures[i])
        {
            if (resolvedTexture.m_texture)
            {
                unsigned int slot = resolvedTexture.m_textureSetup->m_materialSlotID;

                materialSetup.TextureLoaded(
                    *resolvedTexture.m_textureSetup,
                    resolvedTexture.m_texture);

                m_textures[i][slot] = resolvedTexture.m_texture;
            }
        }
    }
}


bool Material::GetUVChannelForMaterialSlotID(const int materialSlotID, unsigned int& uvChannel) const
{
    if (HasMaterialSlot(materialSlotID))
    {
        uvChannel = (unsigned int)m_materialSlotToUVChannel[materialSlotID];
        return true;
    }

    return false;
}

// TODO: move to header so GetUVChannelForMaterialSlotID() can inline it?
bool Material::HasMaterialSlot(const int materialSlotID) const
{
    return (materialSlotID < m_materialSlotToUVChannel.size() && m_materialSlotToUVChannel[materialSlotID] != -1);
}

// TODO: something needs to create/destroy all the Textures, as MaterialSlot ctor/dtor did
// also something needs to init the vertex data, as the case for MaterialSlotID_Height0 does in SetMaterialSlotData() below

/*void Material::SetMaterialSlotData(const MaterialSlotID slotID, const MaterialTextureSetup& textureSetup)
{
    assert(slotID < num_MaterialSlotID);

    MaterialSlotData* slotData = &m_materialSlotData[slotID];
    slotData->Init(textureSetup);

    switch (slotID)
    {
    case MaterialSlotID_Diffuse0:
    case MaterialSlotID_Normal0:
    case MaterialSlotID_Specular0:
        // no extra setup necessary
        break;

    case MaterialSlotID_DetailNormal0:
    case MaterialSlotID_DetailNormal1:
    case MaterialSlotID_DetailNormal2:
        // don't forget to set pixel shader detail vars
        break;

    case MaterialSlotID_Height0:
        {
            VertexConstantBufferData* vertexData = GetVertexConstantBufferCache();

            DirectX::XMFLOAT4 heightData;
            heightData.x = 1.0f / slotData->m_texture->GetWidth();
            heightData.y = 1.0f / slotData->m_texture->GetHeight();
            vertexData->m_oneOverHeightMapSize = DirectX::XMLoadFloat4(&heightData);
        }
        break;

    case MaterialSlotID_Reflect0:
        assert(textureSetup.m_isCubeMap);
        break;

    default:
        assert(0);
        break;
    }
}*/

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
