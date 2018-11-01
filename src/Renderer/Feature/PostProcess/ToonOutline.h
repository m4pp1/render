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
class ToonShading;

class ToonOutline : public PostProcess, public TweakClass
{
public:
    ToonOutline(Device* device, ToonShading* toonShading, Texture* normals, Texture* depthStencil);
    ~ToonOutline();

    virtual const char* GetName() const { return "Toon"; }
    virtual void Render(Device* device, Texture* source, Texture* target);
    virtual bool ShouldBeRendered(Device* device) const;

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    Texture* m_normals;
    Texture* m_depthStencil;

    struct ToonConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
        float               m_normalMult;
        float               m_depthMult;
        float               m_outlineThreshold;
    } m_cbCopy;

    ToonShading* m_toonShading;
    FullScreenEffect* m_effect;
    ConstantBuffer* m_ToonConstantBuffer;
    TextureSampler* m_ToonTextureSampler;
};