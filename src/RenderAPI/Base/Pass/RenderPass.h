#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/BlendState.h"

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

    struct Base
    {
        std::string             m_name;
        bool                    m_transitionToWrite;
    };

    struct Input : public Base
    {
        std::vector<Texture*>   m_swapTextures; // TODO_MERGE_RENDER_TARGET_SWAP_CHAIN
        bool                    m_canBindAsInput;
    };

    struct Output : public Base
    {
        std::vector<Texture*>   m_renderTargetSwapTextures; // TODO_MERGE_RENDER_TARGET_SWAP_CHAIN
        LoadOp                  m_loadOp;
        BlendMode               m_blendMode;
        bool                    m_isPresent;
    };

    RenderPassSetup(const char* name)
        : m_name(name)
        , m_depthStencil(nullptr)
    {
    }

    /* TODO: come back to this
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
    }*/

    std::string                 m_name;
    std::vector<Input>          m_inputs;
    std::vector<Output>         m_outputs;
    Texture*                    m_depthStencil; // TODO: depth stencil should probably be an output, but transition rules would differ and we don't need a chain
};

#if 1 // just gutting the interface for now, i think this becomes largely internal
class RenderPass
{
public:
    virtual ~RenderPass() {}

protected:
    RenderPass() {}
    RenderPass(const RenderPass&);
};
#else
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
#endif