#ifdef YAY_VULKAN
    #define VK_BINDING(BINDING_ID, SET_ID)   [[vk::binding(BINDING_ID, SET_ID)]]

    //
    // DescriptorSets
    //

    #define DescriptorSet_Global    0
    #define DescriptorSet_Material  1
    #define DescriptorSet_Lighting  2

    // DescriptorSet_Global bindings
    #define GlobalDescriptorSetBinding_VertGlobalUniforms   0
    #define GlobalDescriptorSetBinding_ObjectMatrixUniforms 1

    // DescriptorSet_Material bindings
    #define MaxMaterialUniformBuffers_Vert 4
    #define MaxMaterialUniformBuffers_Frag 4

    #define MaxMaterialSamplers_Vert 8
    #define MaxMaterialSamplers_Frag 8

    /*  0 */ #define MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer    0
    /*  4 */ #define MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer    MaterialDescriptorSetBinding_FirstVertMaterialUniformBuffer + MaxMaterialUniformBuffers_Vert
    /*  8 */ #define MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture      MaterialDescriptorSetBinding_FirstFragMaterialUniformBuffer + MaxMaterialUniformBuffers_Frag
    /* 16 */ #define MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture      MaterialDescriptorSetBinding_FirstVertMaterialSlotTexture + MaxMaterialSamplers_Vert

    // DescriptorSet_Lighting bindings
    #define LightingDescriptorSetBinding_LightingUniforms   0

    //
    // GenericMaterial Samplers (relative to MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture)
    // see enum GenericMaterialSlotID (reuse naming?)
    //

    /* 16 */ #define MaterialDescriptorSet_DiffuseTexture    MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 0
    /* 17 */ #define MaterialDescriptorSet_NormalTexture     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 1
    /* 18 */ #define MaterialDescriptorSet_Specular          MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 2
    /* 19 */ #define MaterialDescriptorSet_Height            MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 3
    /* 20 */ #define MaterialDescriptorSet_Reflect           MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 4
    /* 21 */ #define MaterialDescriptorSet_DetailNormal0     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 5
    /* 22 */ #define MaterialDescriptorSet_DetailNormal1     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 6
    /* 23 */ #define MaterialDescriptorSet_DetailNormal2     MaterialDescriptorSetBinding_FirstFragMaterialSlotTexture + 7

    //
    #define MaterialUniformSlot_Default 2

#else
    #define VK_BINDING(BINDING_ID, SET_ID)
#endif
