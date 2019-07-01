#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Device.h"

Material::Material(const MaterialSetup& setup/*, const MaterialSlots& materialSlots*/)
    : m_name(setup.m_name)
    , m_refCount(1)
    , m_sceneRenderPass(setup.m_sceneRenderPass)
    //, m_materialSlots(materialSlots)
{
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        m_defines[shaderType] = setup.m_defines[shaderType];
}

Material::~Material()
{
}

/*Texture* Material::GetTexture(ShaderType shaderType, const int materialSlotID)
{
    assert(shaderType < num_ShaderType);
    return m_materialSlots.m_slots[shaderType][materialSlotID].m_texture; // let std::vector handle the bounds test
}

bool Material::GetUVChannelForMaterialSlotID(ShaderType shaderType, const int materialSlotID, unsigned int& uvChannel) const
{
    if (HasMaterialSlot(shaderType, materialSlotID))
    {
        uvChannel = m_materialSlots.m_slots[shaderType][materialSlotID].m_uvChannel;
        return true;
    }

    return false;
}

// TODO: move to header so GetUVChannelForMaterialSlotID() can inline it?
bool Material::HasMaterialSlot(ShaderType shaderType, const int materialSlotID) const
{
    return (materialSlotID < m_materialSlots.m_slots[shaderType].size() && m_materialSlots.m_slots[shaderType][materialSlotID].m_uvChannel != -1);
}

bool Material::IsUVChannelRequired(ShaderType shaderType, const unsigned int uvChannel) const
{
    assert(shaderType < num_ShaderType);
    for (const MaterialSlot& slot : m_materialSlots.m_slots[shaderType])
        if (slot.m_uvChannel == uvChannel)
            return true;

    return false;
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
