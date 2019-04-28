#include "stdafx.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/MaterialSlot.h"

void MaterialSetup::LoadTexturesInto(MaterialSlots& slotsOut)
{
    for (size_t shaderType = 0; shaderType < num_ShaderType; ++shaderType)
    {
        unsigned int requiredSlots = GetRequiredSlots((ShaderType)shaderType);

        if (requiredSlots > 0)
        {
            std::vector<MaterialSlot>& slotArray = slotsOut.m_slots[shaderType];
            slotArray.resize(requiredSlots);

            for (const MaterialTextureSetup& textureSetup : m_textures[shaderType])
            {
                MaterialSlot& slot = slotArray[textureSetup.m_materialSlotID];

                // run the loader logic
                slot.Init(textureSetup);

                // call our virtual function to add defines, set uniform data etc
                TextureLoaded(textureSetup, slot.m_texture);
            }
        }
    }
}
