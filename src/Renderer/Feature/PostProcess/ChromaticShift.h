#include "stdafx.h"
#pragma once

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class Texture;
class FullScreenEffect;
class TextureSampler;
class ConstantBuffer;

class ChromaticShift : public PostProcess, public TweakClass
{
public:
    ChromaticShift(Device* device);
    ~ChromaticShift();

    virtual const char* GetName() const { return "ChromaticShift"; }
    virtual void Render(Device* device, Texture* in, Texture* out);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    struct VertexConstantBufferData
    {
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct PixelConstantBufferData
    {
        DirectX::XMFLOAT2   m_bulge;
    };

    FullScreenEffect* m_effect;
    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_pixelConstantBuffer;
    TextureSampler* m_textureSampler;
    Texture* m_testImage;

    PixelConstantBufferData m_cbCopy;
};
