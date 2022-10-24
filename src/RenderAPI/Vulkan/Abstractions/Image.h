#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class LogicalDevice;
class CommandBuffer;
class Queue;
class ImageArrayLoader;

//test to see look for transition costs
//#define IMAGE_FORCE_GENERAL

struct Image
{
    #ifdef IMAGE_FORCE_GENERAL
    static const VkImageLayout DefaultReadLayout = VK_IMAGE_LAYOUT_GENERAL;
    #else
    static const VkImageLayout DefaultReadLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    #endif

    void InitFromFile(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const char* name, const std::vector<std::string>& filenames, VkImageCreateFlags flags, bool allowRead, bool forceLinear, bool generateMips);
    void InitDepthBuffer(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, uint32_t mipLevels, uint32_t arrayLayers, VkImageUsageFlagBits usage);
    void Done(LogicalDevice* logicalDevice);

    void CheckImageLayout(uint32_t baseMip, uint32_t numMips, uint32_t baseLayer, uint32_t numLayers, VkImageLayout oldLayout) const;
    void SetImageLayout(uint32_t baseMip, uint32_t numMips, uint32_t baseLayer, uint32_t numLayers, VkImageLayout newLayout); // strictly: internal use only
    void TransitionImageLayout(
        VkCommandBuffer commandBuffer, 
        uint32_t baseMip, uint32_t numMips,
        uint32_t baseLayer, uint32_t numLayers,
        VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, VkImageAspectFlagBits aspectFlags);

    void PopulateBufferImageCopy(VkBufferImageCopy& bufferImageCopy) const; // assumes Init() has been called to set members

    VkImage         m_vkImage;
    VkDeviceMemory  m_vkMemory;

    std::string     m_name;
    int             m_width, m_height, m_depth;
    uint32_t        m_mipLevels;
    uint32_t        m_numLayers;
    VkFormat        m_format;
    size_t          m_size;

    static const VkFormat sDepthFormat = VK_FORMAT_D24_UNORM_S8_UINT;

//private:
    void Init(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, uint32_t depth, uint32_t mipLevels, uint32_t arrayLayers, VkFormat format, VkImageTiling tiling, VkImageCreateFlags flags, VkImageUsageFlagBits usage);
    void InitNonVk(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, uint32_t depth, uint32_t mipLevels, uint32_t arrayLayers, VkFormat format);
    void SetName(LogicalDevice* logicalDevice, const char* name);
    void GenerateMipMaps(Queue* queue, CommandBuffer* commandBuffer, const ImageArrayLoader& arrayLoader);

    // clearly this is very basic and assumes no parallel use
    struct SubresourceState
    {
        VkImageLayout m_imageLayout;
    };
    SubresourceState* m_subresourceState = nullptr;
    size_t GetNumSubresourceState() const { return m_mipLevels * m_numLayers; }
    const SubresourceState* GetSubresourceState(uint32_t mip, uint32_t layer) const { return &m_subresourceState[mip + m_mipLevels * layer]; }
    SubresourceState* GetSubresourceState(uint32_t mip, uint32_t layer) { return &m_subresourceState[mip + m_mipLevels * layer]; }
};