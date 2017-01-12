#include "stdafx.h"
#pragma once

#include "Feature/FullScreenEffect.h"

class Device;
class Texture;
class TextureSampler;
class ConstantBuffer;
class BlendState;
class FullScreenEffect;

class Bloom
{
public:
    Bloom(Device* device);
    ~Bloom();

    void Apply(Texture* buffer);

private:
    void Blur(Texture* inBuffer, Texture* outBuffer, float xMul, float yMul, float lumMul);
    void Add(Texture* vBlur, Texture* outBuffer);

    struct BlurVertexConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct BlurPixelConstantBuffer
    {
        float               m_multiplier;
    };

    Device* m_device;

    Texture* m_hOutput;
    Texture* m_vOutput;

    FullScreenEffect* m_blurEffect;
    ConstantBuffer* m_blurVertexConstantBuffer;
    ConstantBuffer* m_blurPixelConstantBuffer;
    TextureSampler* m_blurTextureSampler;
    BlendState* m_addBlend;
};
