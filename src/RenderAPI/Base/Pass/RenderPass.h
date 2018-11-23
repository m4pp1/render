#pragma once
#include "stdafx.h"

class Texture;
class RenderPass;

struct RenderPassSetup
{
    enum LoadOp
    {
        LoadOp_Load,        // load original texture
        LoadOp_Clear,       // explicitly clear texture
        LoadOp_DontCare,    // previous contents don't matter (as we will overwrite them)

        num_LoadOp
    };

    RenderPassSetup()
        : m_numTarget(1)
        , m_depthStencil(true)
        , m_inputPass(nullptr)
        , m_transitionOutputToRead(true) // next operation on texture we are writing to is a read (generally going to be the case)
        , m_transitionInputToWrite(false) // otherwise will leave it as read
        , m_finalPass(false)
        , m_loadOp(LoadOp_DontCare)
    {
    }

    bool Matches(const RenderPassSetup& other) const
    {
        return
            m_numTarget == other.m_numTarget &&
            m_depthStencil == other.m_depthStencil &&
            (m_inputPass != nullptr) == (other.m_inputPass != nullptr) &&
            m_finalPass == other.m_finalPass &&
            m_loadOp == other.m_loadOp &&
            m_transitionOutputToRead == other.m_transitionOutputToRead &&
            m_transitionInputToWrite == other.m_transitionInputToWrite;
    }

    int         m_numTarget;
    bool        m_depthStencil;
    RenderPass* m_inputPass;
    bool        m_finalPass;
    LoadOp      m_loadOp;
    bool        m_transitionOutputToRead;
    bool        m_transitionInputToWrite;
    // TODO: const RenderTargetFormat renderTargetFormat, probably per target
};

// TODO: really swapindex stuff should not have leaked into here
class RenderPass
{
public:
    friend class VulkanRenderPass;

    virtual ~RenderPass();

    // these will not be exposed for the final pass
    struct SwapIndexTextureSet
    {
        std::vector<Texture*>   m_targetTextures;
    };

    size_t GetNumSwapIndex() const { return m_swapIndexTextureSets.size(); }
    SwapIndexTextureSet& GetTargetTextures(const size_t swapIndex) { return m_swapIndexTextureSets[swapIndex]; }
    Texture* GetDepthStencil() { return m_depthStencilTexture; }

protected:
    RenderPass(const RenderPass&);
    RenderPass(const std::vector<SwapIndexTextureSet>& colourTextures, Texture* depthStencilTexture)
        : m_swapIndexTextureSets(colourTextures)
        , m_depthStencilTexture(depthStencilTexture)
    {
    }

    std::vector<SwapIndexTextureSet> m_swapIndexTextureSets;
    Texture* m_depthStencilTexture;
};
