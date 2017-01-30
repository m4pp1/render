#include "stdafx.h"
#pragma once

#include "Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class FullScreenEffect;
class TextureSampler;
class ConstantBuffer;

class ToneMap : public PostProcess, public TweakClass
{
public:
    ToneMap(Device* device);
    ~ToneMap();

    virtual const char* GetName() const { return "ToneMap"; }
    virtual void Render(Device* device, Texture* in, Texture* out);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();
    void RenderGraph(Device* device);
    float Tone(float x) const;

    struct PixelConstantBufferData
    {
        // STEVEM
        float       m_a;
        float       m_b;
        float       m_c;
        float       m_d;
        // extra HABLE values
        float       m_e;
        float       m_f;
        float       m_exposureBias;
        float       m_w;
    };

    FullScreenEffect* m_effect;
    ConstantBuffer* m_pixelConstantBuffer;
    TextureSampler* m_textureSampler;

    class Graph* m_graph;

    PixelConstantBufferData m_cbCopy;
};