#include "stdafx.h"
#include "Renderer/Loader/MaterialPatch.h"
#include "Renderer/Material/GenericMaterial.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "System/ConfigFile.h"

void TexturePatch(GenericMaterialSlotID slot, const char* filename, GenericMaterialSetup& materialSetup)
{
    ShaderType shaderType = ShaderType_Frag;
    GenericMaterialTextureSetup texSetup(slot);

    if (materialSetup.HasMaterialSlot(shaderType, slot))
    {
        MaterialTextureSetup* oldTexSetup = (GenericMaterialTextureSetup*)materialSetup.GetTextureSlot(shaderType, slot); // changes type and constness
        
        #if 0 // using copy ctor means we keep the texture, could be useful
        texSetup = GenericMaterialTextureSetup(*castTexSetup); // will cause AddRef()
        #else // for now, will just copy things which are likely to be useful
        texSetup.m_uvChannel = oldTexSetup->m_uvChannel;
        texSetup.m_sampler = oldTexSetup->m_sampler;
        #endif

        materialSetup.FreeTexture(shaderType, slot);
    }

    if (texSetup.m_name.size() == 0)
        texSetup.m_name = filename;

    texSetup.m_filenames.clear();
    texSetup.m_filenames.push_back(filename);

    if (slot == GenericMaterialSlotID_Normal0 ||
        slot == GenericMaterialSlotID_Height0)
    {
        texSetup.m_forceLinear = true;
    }

    // TODO: strtok() with : to extract: uv channel, uAddressing, vAddressing

    materialSetup.SetTexture(shaderType, texSetup);
}


void MaterialPatch(const ConfigFile::Section& section, GenericMaterialSetup& materialSetup)
{
    // possibly see GetGenericMaterialSlotName()
    if (const char* data = section.GetValue("diffuse"))
        TexturePatch(GenericMaterialSlotID_Diffuse0, data, materialSetup);
    if (const char* data = section.GetValue("normal"))
        TexturePatch(GenericMaterialSlotID_Normal0, data, materialSetup);
    // TODO: other slots

    GenericMaterialVertexConstantBufferData& vertData = materialSetup.m_genericVert;
    GenericMaterialPixelConstantBufferData& fragData = materialSetup.m_genericFrag;
    // TODO: vert/frag data
}

void MaterialPatch(const ConfigFile& configFile, GenericMaterialSetup& materialSetup)
{
    for (const ConfigFile::Section& section : configFile.GetSections())
    {
        if (section.m_name == "materialpatch")
        {
            if (const char* name = section.GetValue("name"))
            {
                if (materialSetup.m_name == name) // TODO: regex
                {
                    MaterialPatch(section, materialSetup);
                }
            }
        }
    }
}
