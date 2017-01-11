#include "stdafx.h"
#pragma once

class Device;
class Texture;
class TextureSampler;
class VertexShader;
class PixelShader;
class VertexBuffer;
class ConstantBuffer;
class BlendState;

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

    VertexShader* m_blurVertexShader;
    PixelShader* m_blurPixelShader;
    VertexBuffer* m_blurVertexBuffer;
    ConstantBuffer* m_blurConstantBuffer;
    TextureSampler* m_blurTextureSampler;
    BlendState* m_addBlend;
};
