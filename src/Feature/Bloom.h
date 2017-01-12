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
    void Blur(Texture* inBuffer, Texture* outBuffer, float xMul, float yMul);
    void Add(Texture* vBlur, Texture* outBuffer);

    struct BlurConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    Device* m_device;

    Texture* m_hOutput;
    Texture* m_vOutput;

    FullScreenEffect* m_blurEffect;
    ConstantBuffer* m_blurConstantBuffer;
    TextureSampler* m_blurTextureSampler;
    BlendState* m_addBlend;
};
