#include "stdafx.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Device.h"

Material::Material(const MaterialSetup& setup, const MaterialSlots& materialSlots)
    : m_name(setup.m_name)
    , m_refCount(1)
    , m_sceneRenderPass(setup.m_sceneRenderPass)
    , m_materialSlots(materialSlots)
{
    for (int shaderType = 0; shaderType < num_ShaderType; ++shaderType)
        m_defines[shaderType] = setup.m_defines[shaderType];
}

Material::~Material()
{
}

// this is a bit weird, as HasMaterialSlot() duplicates some of this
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

void Material::AddRef()
{
    ++m_refCount;
}

ULONG Material::Release()
{
    assert(m_refCount);
    return --m_refCount;
}
