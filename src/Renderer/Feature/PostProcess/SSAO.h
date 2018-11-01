#include "stdafx.h"
#pragma once

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class Texture;
class TextureSampler;
class ConstantBuffer;
class BlendState;
class FullScreenEffect;

class SSAO : public PostProcess, public TweakClass
{
public:
    SSAO(Device* device, Texture* depthTexture, Texture* normalTexture);
    ~SSAO();

    virtual const char* GetName() const { return "SSAO"; }
    virtual void Render(Device* device, Texture* source, Texture* target);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    struct SSAOPixelConstantBuffer
    {
        DirectX::XMFLOAT2   g_screenSize;
        DirectX::XMFLOAT2   g_randomTextureSize;
        float               g_scale;
        float               g_bias;
        float               g_sampleRadius;
        float               g_intensity;
    } m_cbCopy;

    FullScreenEffect* m_effect;
    ConstantBuffer* m_pixelConstantBuffer;

    TextureSampler* m_textureSampler;
    TextureSampler* m_depthSampler;
    TextureSampler* m_randomSampler;

    Texture* m_depthTexture;
    Texture* m_normalTexture;
    Texture* m_randomNormalTexture;

    Texture* m_testTexture;
};
