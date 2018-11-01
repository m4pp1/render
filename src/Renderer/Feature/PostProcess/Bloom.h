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

class Bloom : public PostProcess, public TweakClass
{
public:
    Bloom(Device* device);
    ~Bloom();

    virtual const char* GetName() const { return "Bloom"; }
    virtual void Render(Device* device, Texture* source, Texture* target);
    virtual const Device::RenderTargetFormat GetFormat() const { return Device::RenderTargetFormat_BackBufferCompatible; } // potentially buggy way to force all bloom targets to clamp

private:
    void Blur(Device* device, Texture* inBuffer, Texture* outBuffer, float xMul, float yMul, float lumMul);
    void Add(Device* device, Texture* vBlur, Texture* outBuffer);

    struct BlurVertexConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct BlurPixelConstantBuffer
    {
        float               m_multiplier;
    };

    Texture* m_hOutput;
    Texture* m_vOutput;

    FullScreenEffect* m_blurEffect;
    ConstantBuffer* m_blurVertexConstantBuffer;
    ConstantBuffer* m_blurPixelConstantBuffer;
    TextureSampler* m_blurTextureSampler;
    BlendState* m_addBlend;

    float m_value;
};
