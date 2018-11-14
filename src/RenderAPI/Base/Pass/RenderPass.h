#pragma once
#include "stdafx.h"

class Texture;
class RenderPass;

struct RenderPassSetup
{
    RenderPassSetup()
        : m_numTarget(1)
        , m_depthStencil(true)
        , m_inputPass(nullptr)
        , m_finalPass(false)
    {
    }

    bool Matches(const RenderPassSetup& other) const
    {
        return
            m_numTarget == other.m_numTarget &&
            m_depthStencil == other.m_depthStencil &&
            (m_inputPass != nullptr) == (other.m_inputPass != nullptr) &&
            m_finalPass == other.m_finalPass;
    }

    int         m_numTarget;
    bool        m_depthStencil;
    RenderPass* m_inputPass;
    bool        m_finalPass;
    // TODO: const RenderTargetFormat renderTargetFormat, probably per target
};

class RenderPass
{
public:
    friend class VulkanRenderPass;

    virtual ~RenderPass()
    {
    }

    // these will not be exposed for the final pass, 
    // as they are dynamic so i have no way of setting them at construction time
    Texture* GetColourTexture(const size_t colourIndex, const size_t swapIndex) { return m_targetTextures[colourIndex].m_swapTexture[swapIndex]; }
    Texture* GetDepthStencil() { return m_depthStencilTexture; }

protected:
    struct TargetTexture
    {
        std::vector<Texture*>   m_swapTexture;
    };

    RenderPass(const RenderPass&);
    RenderPass(const std::vector<TargetTexture>& colourTextures, Texture* depthStencilTexture) 
        : m_targetTextures(colourTextures)
        , m_depthStencilTexture(depthStencilTexture)
    {
    }

    std::vector<TargetTexture> m_targetTextures;
    Texture* m_depthStencilTexture;
};
