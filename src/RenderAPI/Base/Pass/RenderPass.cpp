#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Base/Texture/Texture.h"

/* TODO: remove file
RenderPass::~RenderPass()
{
    for (SwapIndexTextureSet& swapIndexTextureSet : m_swapIndexTextureSets)
        for (Texture* texture : swapIndexTextureSet.m_targetTextures)
            delete texture;

    delete m_depthStencilTexture;
}
*/