// copy of AntiAlias.h
#include "stdafx.h"
#pragma once

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class FullScreenEffect;
class ConstantBuffer;
class TextureSampler;
class Texture;

class ToonShading : public PostProcess, public TweakClass
{
public:
    ToonShading(Device* device, Texture* diffuse);
    ~ToonShading();

    virtual const char* GetName() const { return "Toon"; }
    virtual void Render(Device* device, Texture* source, Texture* target);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    Texture* m_diffuse;
    Texture* m_toonLumTexture;

    struct ToonConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
    } m_cbCopy;

    FullScreenEffect* m_effect;
    ConstantBuffer* m_ToonConstantBuffer;
    TextureSampler* m_ToonTextureSampler;
};