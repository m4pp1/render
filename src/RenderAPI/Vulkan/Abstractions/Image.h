#pragma once
#include "stdafx.h"
#include "VulkanCommon.h"

class LogicalDevice;
class CommandBuffer;
class Queue;
class ImageArrayLoader;

//test to see look for transition costs
#define IMAGE_FORCE_GENERAL

struct Image
{
    #ifdef IMAGE_FORCE_GENERAL
    static const VkImageLayout DefaultReadLayout = VK_IMAGE_LAYOUT_GENERAL;
    #else
    static const VkImageLayout DefaultReadLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    #endif

    void InitFromFile(LogicalDevice* logicalDevice, CommandBuffer* commandBuffer, const char* name, const std::vector<std::string>& filenames, VkImageCreateFlags flags, bool allowRead, bool forceLinear, bool generateMips);
    void InitDepthBuffer(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, VkImageUsageFlagBits usage);
    void Done(LogicalDevice* logicalDevice);

    void TransitionImageLayout(VkCommandBuffer commandBuffer, uint32_t arrayLayers, uint32_t mipLevels, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, VkImageAspectFlagBits aspectFlags) const;

    void PopulateBufferImageCopy(VkBufferImageCopy& bufferImageCopy) const; // assumes Init() has been called to set members

    std::string     m_name;
    VkImage         m_vkImage;
    VkDeviceMemory  m_vkMemory;
    int             m_width, m_height, m_depth;
    uint32_t        m_layers; // TODO: rename to something omre clear, eg. m_numLayers or m_numArray
    uint32_t        m_mipLevels;
    VkFormat        m_format;
    size_t          m_size;
    // strictly: internal
    mutable VkImageLayout m_imageLayout; // i had reservations about even trying to store this as we could have any number of command lists running, in practice this code is quite simple ;P

    static const VkFormat sDepthFormat = VK_FORMAT_D24_UNORM_S8_UINT;

//private:
    void Init(LogicalDevice* logicalDevice, const char* name, uint32_t width, uint32_t height, uint32_t depth, uint32_t arrayLayers, uint32_t mipLevels, VkFormat format, VkImageTiling tiling, VkImageCreateFlags flags, VkImageUsageFlagBits usage);
    void GenerateMipMaps(Queue* queue, CommandBuffer* commandBuffer, const ImageArrayLoader& arrayLoader);
};