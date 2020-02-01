#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Vulkan/Abstractions/ImageSampler.h"

class VulkanTextureSampler : public TextureSampler
{
public:
    VulkanTextureSampler(const TextureSamplerSetup& samplerSetup);
    ~VulkanTextureSampler();

    ImageSampler m_imageSampler;
};
