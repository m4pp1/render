// has Attach scope
// purely internal now

#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Pass/Pass.h"
#include "RenderAPI/Core/DebugUtil/ResourceName.h"
#include "RenderAPI/Vulkan/Vulkan.h"

// all RenderPassSetup::Output encountered with m_isFirstUse will set their initialLayout to VK_IMAGE_LAYOUT_UNDEFINED
// which should hopefully help vulkan. we'll change their Image.m_imageLayout through the frame as 'RenderPass'es run
// the logic at the end of PassChain::Attach_SetNextLayouts() ensures they are left in reasonable defaults (write) at the end of the frame.
// this will only work if we have a single PassChain (current use case), because we assume everything start undefined per PassChain.
// it also won't work with USE_BUFFER_PER_SWAP_INDEX for things which read previous frame's input (taa without TAA_DOUBLE_BUFFER), 
// though i suspect it's possible to fix that with an 'input targets previous swapindex' flag in a few places in Texture.
#define VK_ALL_TEXTURES_START_UNDEFINED

// not strictly necessary, but with this defined our m_imageLayout assert is more precise.
// without it, we can get away with the resource being in any state when 'transition.m_from == VK_IMAGE_LAYOUT_UNDEFINED'
#ifdef VK_ALL_TEXTURES_START_UNDEFINED
    // can't work
#else
    #define VK_STRICT_INITIAL_LAYOUT
#endif

// if defined, use a separate buffer per swap index
// this uses a lot of memory (particularly at 4k) and we're getting away with only one depth buffer, so hopefully ok without this
//#define USE_BUFFER_PER_SWAP_INDEX // re-instated for android. always seemed wrong we could get away without this on windows

class LogicalDevice;
class SwapChain;
class VulkanTexture;

class VulkanRenderPass : public Pass // TODO: VulkanPass
{
public:
    VulkanRenderPass(
        const PassSetup& renderPassSetup,
        const SwapChain& swapChain);
    ~VulkanRenderPass();

    void Begin(uint32_t swapIndex, const VkExtent2D& extent, CommandBuffer* commandBuffer);
    void End(CommandBuffer* commandBuffer);

    static void StaticDestroyVkRenderPasses();

    u32 GetCompatHash() { return m_compatHash; }
    VkRenderPass Get(uint32_t& numNonDepthOutputs) const { numNonDepthOutputs = m_numNonDepthOutputs;  return m_vkRenderPass; }

private:
    struct SetupToPass
    {
        void Dump(const PassSetup& setup) const;

        struct Transition
        {
            Transition(VkImageLayout from, VkImageLayout need, VkImageLayout to, bool isOutput, bool isAuto, bool isFirstInputUse) 
                : m_from(from), m_need(need), m_to(to), m_isOutput(isOutput), m_isAuto(isAuto), m_isFirstInputUse(isFirstInputUse) {}
            Transition() {}

            VkImageLayout           m_from;
            VkImageLayout           m_need;
            VkImageLayout           m_to;
            bool                    m_isOutput;
            bool                    m_isAuto;
            bool                    m_isFirstInputUse;
        };

        PassSetup                   m_setup;            // tbh keeping this data is dangerous, the Texture pointers may have been deleted and by bad luck point to other valid allocations
        uint32_t                    m_crc32;
        std::vector<Transition>     m_transitions;      // stored in the order we populate 'framebufferInfo.pAttachments'
        uint32_t                    m_numNonDepthOutputs;
        VkRenderPass                m_vkRenderPass;
    };
    static std::vector<SetupToPass> s_setupToPass;
    const SetupToPass* FindOrCreateRenderPass(const PassSetup& renderPassSetup, const SwapChain& swapChain) const;

    const PassSetup                 m_renderPassSetup; // TODO: m_passSetup
    std::string                     m_name;
    u32                             m_compatHash;
    std::vector<VkFramebuffer>      m_vkFramebuffers;
    VkRenderPass                    m_vkRenderPass;
    std::vector<VkClearValue>       m_clearValues;
    uint32_t                        m_numNonDepthOutputs;

    struct TextureTransition : SetupToPass::Transition
    {
        TextureTransition(const Transition& transition, Texture* texture, const TextureViewData& viewData) 
            : SetupToPass::Transition(transition), m_texture(texture), m_viewData(viewData)
        {}

        Texture* m_texture;
        TextureViewData m_viewData;
    };
    std::vector<TextureTransition>  m_textureTransitions;
    std::vector<VkImage>            m_debugImageRefs;
};