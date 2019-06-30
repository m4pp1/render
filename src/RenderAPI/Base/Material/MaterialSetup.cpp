#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"
#include "RenderAPI/Core/Manager/TextureManager.h"

void MaterialSetup::SetTexture(ShaderType shaderType, const MaterialTextureSetup& textureSetup)
{
#if 0 // looking up by id is bad, especially when it's -1, but tbh even then we break on lighting
    MaterialTextureSetup* setup = GetTexture(shaderType, textureSetup.m_materialSlotID);
    if (setup)
    {
        // free previous data
        TextureManager::Free(setup->m_existingTexture);

        // overwrite with new data
        *setup = textureSetup;
    }
    else
#else
    MaterialTextureSetup* setup;
#endif
    {
        // allocate new data
        m_textures[shaderType].push_back(textureSetup);
        setup = &m_textures[shaderType].back();
    }

    // load the texture early. moved from MaterialSlot::Init()
    if (setup->m_existingTexture)
        TextureManager::AddRef(setup->m_existingTexture);
    else
        setup->m_existingTexture = TextureManager::Load(*setup);

    TextureLoaded(*setup);
}

//void MaterialSetup::LoadTexturesInto(MaterialSlots& slotsOut) const
//{
//    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
//    {
//        unsigned int requiredSlots = GetRequiredSlots((ShaderType)shaderType);
//
//        if (requiredSlots > 0)
//        {
//            std::vector<MaterialSlot>& slotArray = slotsOut.m_slots[shaderType];
//            slotArray.resize(requiredSlots);
//
//            for (const MaterialTextureSetup& textureSetup : m_textures[shaderType])
//            {
//                MaterialSlot& slot = slotArray[textureSetup.m_materialSlotID];
//
//                // run the loader logic
//                slot.Init(textureSetup);
//            }
//        }
//    }
//}
