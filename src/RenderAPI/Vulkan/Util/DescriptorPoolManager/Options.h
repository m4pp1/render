#pragma once

// by default we create "DescriptorSetLayout"s per-Material (sharing where possible) from reflection of the shader code.
// the below define instead uses a single fixed setup instead for all materials
//#define FALLBACK_USE_LEGACY_LAYOUT // should generally be off

#ifdef FALLBACK_USE_LEGACY_LAYOUT
namespace LegacyFixedMaterialLayout
{
    static const int MaxMaterialUniformBuffers_Vert = 6;
    static const int MaxMaterialUniformBuffers_Frag = 6;
    static const int MaxMaterialUniformBuffers_Total = MaxMaterialUniformBuffers_Vert + MaxMaterialUniformBuffers_Frag;

    static const int MaxMaterialCombinedImageSamplers_Vert = 8;
    static const int MaxMaterialCombinedImageSamplers_Frag = 12;
    static const int MaxMaterialCombinedImageSamplers_Total = MaxMaterialCombinedImageSamplers_Vert + MaxMaterialCombinedImageSamplers_Frag;

    static const int MaxMaterialStorageBuffers_Vert = 2;
    static const int MaxMaterialStorageBuffers_Frag = 2;
    static const int MaxMaterialStorageBuffers_Total = MaxMaterialStorageBuffers_Vert + MaxMaterialStorageBuffers_Frag;

    static const int MaxMaterialSamplers_Vert = 6;
    static const int MaxMaterialSamplers_Frag = 6;
    static const int MaxMaterialSamplers_Total = MaxMaterialSamplers_Vert + MaxMaterialSamplers_Frag;

    enum MaterialDescriptorSetBindings
    {
        // although it's weird to have the uniforms at the end (complicating renumbering), it does mean that fragment slots line up with GenericMaterialSlotID
        MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer,
        MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer = MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaxMaterialUniformBuffers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture = MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaxMaterialUniformBuffers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture = MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + MaxMaterialCombinedImageSamplers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer = MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + MaxMaterialCombinedImageSamplers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer = MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer + MaxMaterialStorageBuffers_Vert,
        MaterialDescriptorSetBinding_FirstVertMaterialSampler = MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + MaxMaterialStorageBuffers_Frag,
        MaterialDescriptorSetBinding_FirstFragMaterialSampler = MaterialDescriptorSetBinding_FirstVertMaterialSampler + MaxMaterialSamplers_Vert,
    };
}
#endif
