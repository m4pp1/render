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

// DescriptorSet_Lighting bindings
#define LightingDescriptorSetBinding_LightingUniforms   0

//
// GenericMaterial Samplers (relative to MaterialDescriptorSetBinding_FragFirstMaterialSlotTexture)
// see enum GenericMaterialSlotID

#define MaterialDescriptorSet_DiffuseTexture    0
#define MaterialDescriptorSet_NormalTexture     1
