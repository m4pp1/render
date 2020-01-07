#ifdef YAY_VULKAN
    // struct Vulkan::PushConstants
    [[vk::push_constant]] cbuffer pc
    {
        uint gObjectIndex;
        float g_fade;
    };
#endif