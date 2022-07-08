// VULKAN_DEFERRED_DESTROY macro defined by caller
// definitely don't #pragma once ;P

VULKAN_DEFERRED_DESTROY(Framebuffer,			vkDestroyFramebuffer(vkLogicalDevice, data.Framebuffer, nullptr))
VULKAN_DEFERRED_DESTROY(RenderPass,				vkDestroyRenderPass(vkLogicalDevice, data.RenderPass, nullptr))
VULKAN_DEFERRED_DESTROY(Sampler,				vkDestroySampler(vkLogicalDevice, data.Sampler, nullptr))
VULKAN_DEFERRED_DESTROY(Buffer,					vkDestroyBuffer(vkLogicalDevice, data.Buffer, nullptr))
VULKAN_DEFERRED_DESTROY(Pipeline,				vkDestroyPipeline(vkLogicalDevice, data.Pipeline, nullptr))
VULKAN_DEFERRED_DESTROY(PipelineLayout,			vkDestroyPipelineLayout(vkLogicalDevice, data.PipelineLayout, nullptr))
VULKAN_DEFERRED_DESTROY(DescriptorSetLayout,	vkDestroyDescriptorSetLayout(vkLogicalDevice, data.DescriptorSetLayout, nullptr))
//VULKAN_DEFERRED_DESTROY(DescriptorPool,         vkDestroyDescriptorPool(vkLogicalDevice, data.DescriptorPool, nullptr))
VULKAN_DEFERRED_DESTROY(Image,					vkDestroyImage(vkLogicalDevice, data.Image, nullptr))
VULKAN_DEFERRED_DESTROY(ImageView,				vkDestroyImageView(vkLogicalDevice, data.ImageView, nullptr))
VULKAN_DEFERRED_DESTROY(DeviceMemory,			m_logicalDevice->Free(data.DeviceMemory))
