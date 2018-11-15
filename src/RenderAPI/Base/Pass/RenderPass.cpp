#include "stdafx.h"
#include "RenderAPI/Base/Pass/RenderPass.h"
#include "RenderAPI/Base/Texture/Texture.h"

RenderPass::~RenderPass()
{
    for (TargetTexture& targetTexture : m_targetTextures)
        for (Texture* texture : targetTexture.m_swapTexture)
            delete texture;

    delete m_depthStencilTexture;
}
