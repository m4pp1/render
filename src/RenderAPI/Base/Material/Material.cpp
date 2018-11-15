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

    for (int shaderType = 0; shaderType < num_Blend; ++shaderType)
        delete m_blendStates[shaderType];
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
}

Material::~Material()
{
    /*delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;*/
}

// potentially we could move this code to the ctor if we can rearrange derived classes
void Material::SetTextures(MaterialSetup& materialSetup, const std::vector<ResolvedTexture>* resolvedShaderTextures)
{
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        std::vector<TextureSlot>& textureSlots = m_textureSlots[shaderType];
        textureSlots.resize(resolvedShaderTextures[shaderType].size());

        for (const ResolvedTexture& resolvedTexture : resolvedShaderTextures[shaderType])
        {
            if (resolvedTexture.m_texture)
            {
                unsigned int slot = resolvedTexture.m_textureSetup->m_materialSlotID;

                materialSetup.TextureLoaded(
                    *resolvedTexture.m_textureSetup,
                    resolvedTexture.m_texture);

                textureSlots[slot].m_texture   = resolvedTexture.m_texture;
                textureSlots[slot].m_uvChannel = resolvedTexture.m_textureSetup->m_uvSource;
            }
        }
    }
}

// this is a bit weird, as HasMaterialSlot() duplicates some of this
bool Material::GetUVChannelForMaterialSlotID(ShaderType shaderType, const int materialSlotID, unsigned int& uvChannel) const
{
    if (HasMaterialSlot(shaderType, materialSlotID))
    {
        uvChannel = m_textureSlots[shaderType][materialSlotID].m_uvChannel;
        return true;
    }

    return false;
}

// TODO: move to header so GetUVChannelForMaterialSlotID() can inline it?
bool Material::HasMaterialSlot(ShaderType shaderType, const int materialSlotID) const
{
    return (materialSlotID < m_textureSlots[shaderType].size() && m_textureSlots[shaderType][materialSlotID].m_uvChannel != -1);
}

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
