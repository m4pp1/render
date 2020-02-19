#ifdef YAY_VULKAN
    #define VK_LOCATION(LOCATION_ID)    [[vk::location(LOCATION_ID)]]

    //
    // for localtion indices, see EVulkanLocation in VulkanDeviceVertexLayout.h
    // likely we can avoid this using reflection
    //

    #define EVulkanLayout_Position           0
    #define EVulkanLayout_Normal             1
    #define EVulkanLayout_BiNormal           2
    #define EVulkanLayout_Tangent            3
    #define EVulkanLayout_BlendIndices       4
    #define EVulkanLayout_BlendWeight        5
    #define EVulkanLayout_Colour0            8
    #define EVulkanLayout_TexCoord0         12
    #define EVulkanLayout_TexCoord1         13
    #define EVulkanLayout_TexCoord2         14

    //
    // likely reuse above for most VS->FS locations
    // so these should not collide with the above
    //

    #define EVulkanTrans_PositionView       16
    #define EVulkanTrans_HeightMapT         17
    #define EVulkanTrans_HeightMapB         18
    #define EVulkanTrans_HeightMapL         19
    #define EVulkanTrans_HeightMapR         20

    #define EVulkanTrans_CurrPos            21
    #define EVulkanTrans_LastPos            22
#else
    #define VK_LOCATION(LOCATION_ID)
#endif