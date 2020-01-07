#include "VulkanBindings.hlsl"
#include "VulkanSemantics.hlsl"

// vk: we list this as VertGlobal, but it'll be used for pixel too (vulkan can share)
// dx: we'll manually bind this into both vert and frag
VK_BINDING(GlobalDescriptorSetBinding_VertGlobalUniforms, DescriptorSet_Global) cbuffer cbPerView : register(b0)
{
    matrix g_mView, g_mProj;
    matrix g_mInvView, g_mInvProj;
    float2 g_vDepthPlanes;
    float2 g_specPowerRange;
}
