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
    #define MaxMaterialSamplers_Frag 8
    #define MaxMaterialSamplers_Vert 8

    #define MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture   0
    #define MaterialDescriptorSetBinding_VertFirstMaterialSlotTexture   8   // MaxMaterialSamplers_Frag
    #define MaterialDescriptorSetBinding_FragMaterialUniforms           16  // MaxMaterialSamplers_Frag + MaxMaterialSamplers_Vert
    #define MaterialDescriptorSetBinding_VertMaterialUniforms           17

    // DescriptorSet_Lighting bindings
    #define LightingDescriptorSetBinding_LightingUniforms   0

    //
    // GenericMaterial Samplers (relative to MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture)
    // see enum GenericMaterialSlotID (reuse naming?)
    //

    #define MaterialDescriptorSet_DiffuseTexture    0
    #define MaterialDescriptorSet_NormalTexture     1
    #define MaterialDescriptorSet_Specular          2
    #define MaterialDescriptorSet_Height            3
    #define MaterialDescriptorSet_Reflect           4
    #define MaterialDescriptorSet_DetailNormal0     5
    #define MaterialDescriptorSet_DetailNormal1     6
    #define MaterialDescriptorSet_DetailNormal2     7
#else
    #define VK_BINDING(BINDING_ID, SET_ID)
#endif
