#include "stdafx.h"
#pragma once

class Device;
class VertexShader;
class PixelShader;
class VertexBuffer;
class ConstantBuffer;
class TextureSampler;
class Texture;

class AntiAlias
{
public:
    AntiAlias(Device* device);
    ~AntiAlias();

    Texture* GetTargetLighting() { return m_targetLighting; }
    void ApplyAntiAliasToBackBuffer(Texture* backBuffer, Texture* deferredNormal);

private:
    Device* m_device;
    class Texture* m_targetLighting;

    struct AntiAliasConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    VertexShader* m_antiAliasVertexShader;
    PixelShader* m_antiAliasPixelShader;
    VertexBuffer* m_antiAliasVertexBuffer;
    ConstantBuffer* m_antiAliasConstantBuffer;
    TextureSampler* m_antiAliasTextureSampler;

    bool m_enabled;
};