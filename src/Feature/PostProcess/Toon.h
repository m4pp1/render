// copy of AntiAlias.h
#include "stdafx.h"
#pragma once

#include "Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class FullScreenEffect;
class ConstantBuffer;
class TextureSampler;
class Texture;

class Toon : public PostProcess, public TweakClass
{
public:
    Toon(Device* device, Texture* diffuse, Texture* normals, Texture* depthStencil);
    ~Toon();

    virtual const char* GetName() const { return "Toon"; }
    virtual void Render(Device* device, Texture* source, Texture* target);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    Texture* m_diffuse;
    Texture* m_normals;
    Texture* m_depthStencil;
    Texture* m_toonLumTexture;

    struct ToonConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
        float               m_normalMult;
        float               m_depthMult;
        float               m_outlineThreshold;
    } m_cbCopy;

    FullScreenEffect* m_effect;
    ConstantBuffer* m_ToonConstantBuffer;
    TextureSampler* m_ToonTextureSampler;

    bool m_enabled;
};