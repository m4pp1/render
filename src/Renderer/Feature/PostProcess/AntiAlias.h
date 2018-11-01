#include "stdafx.h"
#pragma once

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class FullScreenEffect;
class ConstantBuffer;
class TextureSampler;
class Texture;

class AntiAlias : public PostProcess, public TweakClass
{
public:
    AntiAlias(Device* device, Texture* normals, const char* tweakPrefix = "PostProc");
    ~AntiAlias();

    virtual const char* GetName() const { return "AntiAlias"; }
    virtual void Render(Device* device, Texture* source, Texture* target);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    Texture* m_normals;

    struct AntiAliasConstantBuffer
    {
        DirectX::XMFLOAT2   m_pixelSize;
        float               m_extraBlur;
    };

    FullScreenEffect* m_effect;
    ConstantBuffer* m_antiAliasConstantBuffer;
    TextureSampler* m_antiAliasTextureSampler;

    float m_offsetScale;
    float m_extraBlur;
};