#include "stdafx.h"
#pragma once

#include "Renderer/Feature/PostProcess/PostProcess.h"
#include "Tweak/TweakClass.h"

class Device;
class FullScreenEffect;
class TextureSampler;
class ConstantBuffer;
class VertexBuffer;
class DepthStencilState;

class GodRays : public PostProcess, public TweakClass
{
public:
    GodRays(Device* device, Texture* depthStencilBuffer);
    ~GodRays();

    void SetSunPosition(const DirectX::XMFLOAT3& sunPosition, float sunRadius);

    virtual const char* GetName() const { return "GodRays"; }
    virtual bool ShouldBeRendered(Device* device) const;
    virtual void Render(Device* device, Texture* in, Texture* out);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();
    void BuildOcclusionTexture(Device* device, Texture* in, DirectX::XMMATRIX viewPerspMatrix);
    void ApplyGlow(Device* device, Texture* in, Texture* out, DirectX::XMMATRIX viewPerspMatrix);

    struct PixelConstantBufferData
    {
        DirectX::XMFLOAT2   m_sunPositionScreen;
        float               m_exposure;
        float               m_padding;
        DirectX::XMFLOAT3   m_colour;
    };

    DepthStencilState* m_buildOcclusionDepthStencilState;
    FullScreenEffect* m_buildOcclusionEffect;

    FullScreenEffect* m_applyEffect;
    ConstantBuffer* m_pixelConstantBuffer;

    Texture* m_depthStencilBuffer;
    Texture* m_glowSprite;
    Texture* m_occlusionTarget;
    TextureSampler* m_textureSampler;

    PixelConstantBufferData m_cbCopy;
    DirectX::XMFLOAT3 m_sunPosition;
    float m_sunRadius;

    float m_sunGlareScale;
};
