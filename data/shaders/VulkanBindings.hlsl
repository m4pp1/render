#ifdef YAY_VULKAN
    #define VK_BINDING(BINDING_ID, SET_ID)   [[vk::binding(BINDING_ID, SET_ID)]]

    //
    // DescriptorSets
    //

    #define DescriptorSet_View      0
    #define DescriptorSet_Lighting  1
    #define DescriptorSet_Material  2
    #define DescriptorSet_Object    3
    #define DescriptorSet_Skinning  4   // although this breaks the 'in frequency of being set' order, skinning is consider 'extra'

    // DescriptorSet_View bindings
    #define ViewDescriptorSetBinding_GlobalUniforms   0

    // DescriptorSet_Material bindings
    #define MaxMaterialUniformBuffers_Vert 6
    #define MaxMaterialUniformBuffers_Frag 6

    #define MaxMaterialCombinedImageSamplers_Vert 8
    #define MaxMaterialCombinedImageSamplers_Frag 12

    #define MaxMaterialStorageBuffers_Vert 2
    #define MaxMaterialStorageBuffers_Frag 2

    #define MaxMaterialSamplers_Vert 6
    #define MaxMaterialSamplers_Frag 6

    /*  0 */ #define MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer    0
    /*  6 */ #define MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer    MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaxMaterialUniformBuffers_Vert
    /* 12 */ #define MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture      MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaxMaterialUniformBuffers_Frag
    /* 20 */ #define MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture      MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + MaxMaterialCombinedImageSamplers_Vert
    /* 32 */ #define MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer    MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + MaxMaterialCombinedImageSamplers_Frag
    /* 34 */ #define MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer    MaterialDescriptorSetBinding_FirstVertMaterialStorageBuffer + MaxMaterialStorageBuffers_Vert
    /* 36 */ #define MaterialDescriptorSetBinding_FirstVertMaterialSampler          MaterialDescriptorSetBinding_FirstFragMaterialStorageBuffer + MaxMaterialStorageBuffers_Frag
    /* 42 */ #define MaterialDescriptorSetBinding_FirstFragMaterialSampler          MaterialDescriptorSetBinding_FirstVertMaterialSampler       + MaxMaterialSamplers_Vert
    /* 48 */

    // DescriptorSet_Lighting bindings
    #define LightingDescriptorSetBinding_LightingUniforms   0
    #define LightingDescriptorSetBinding_TiledLightIndices  1
    #define LightingDescriptorSetBinding_TiledLights        2
    #define LightingDescriptorSetBinding_ShadowMapTexture   3
    #define LightingDescriptorSetBinding_ShadowMapSampler   4

    // DescriptorSet_Skinning bindings
    #define SkinningDescriptorSetBindings_BoneMatrices      0

    // DescriptorSet_Object bindings
    #define ObjectDescriptorSetBinding_ObjectMatrixUniforms 0

    //
    // GenericMaterial Samplers (relative to MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture)
    // see enum GenericMaterialSlotID (reuse naming?)
    //

    /* 20 */ #define MaterialDescriptorSet_DiffuseTexture    MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0
    /* 21 */ #define MaterialDescriptorSet_NormalTexture     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1
    /* 22 */ #define MaterialDescriptorSet_Specular          MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2
    /* 23 */ #define MaterialDescriptorSet_Height            MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3
    /* 24 */ #define MaterialDescriptorSet_Reflect           MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 4
    /* 25 */ #define MaterialDescriptorSet_DetailNormal0     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 5
    /* 26 */ #define MaterialDescriptorSet_DetailNormal1     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 6
    /* 27 */ #define MaterialDescriptorSet_DetailNormal2     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 7
    /* 28 */ #define MaterialDescriptorSet_Mask              MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 8

    //
    #define MaterialUniformSlot_Default 2
    #define MaterialUniformSlot_Effect  4

#else
    #define VK_BINDING(BINDING_ID, SET_ID)
#endif
