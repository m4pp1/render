#include "stdafx.h"
#pragma once

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class FullScreenEffect;
class TextureSampler;
class ConstantBuffer;
class VertexBuffer;

class ToneMap : public PostProcess, public TweakClass
{
public:
    ToneMap(Device* device);
    ~ToneMap();

    void SetLumContrib(float value);

    virtual const char* GetName() const { return "ToneMap"; }
    virtual void Render(Device* device, Texture* in, Texture* out);
    virtual const Device::RenderTargetFormat GetFormat() const { return Device::RenderTargetFormat_ARGB_Float; }

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void Downscale(Device* device, Texture* input);

    void RebuildReduceTextures(Device* device);
    void RebuildPixelConstantBuffer();

    void RenderGraph(Device* device);
    float Tone(float x) const;

    struct AdaptedLumPixelConstantBufferData
    {
        float       m_dt;
        float       m_tau;
    };

    struct PixelConstantBufferData
    {
        float       m_maxLum;
        float       m_lumContribution;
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

    std::vector<Texture*> m_reduceTextures;
    Texture* m_lastLowest;
    FullScreenEffect* m_reduceEffect;

    Texture* m_adaptedLumTarget;
    FullScreenEffect* m_adaptedLumEffect;
    ConstantBuffer* m_adaptedLumConstantBuffer;
    float m_tau;

    static const int NumStagingTextures = 4; // 4 seemed to be the magic number to stop Map() stalling
    Texture* m_readableAdaptedLumTarget[NumStagingTextures];
    int m_stagingFrame;
    class Graph* m_graph;

    PixelConstantBufferData m_cbCopy;
};