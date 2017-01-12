#include "stdafx.h"
#pragma once

#include "Light/LightingConfig.h"
#include "Light/Light.h" // TODO: remove?

//#define DEFERRED_LIGHTING_DEBUG_POS_BUFFER

class Device;
class DX11RenderTargetTexture;
class TextureSampler;
class Camera;
class VertexShader;
class PixelShader;
class VertexBuffer;
class ConstantBuffer;
class DepthStencilState;
class BlendState;
class Texture;

class DeferredLighting
{
public:
    DeferredLighting(Device* device, const LightingConfig& lightingConfig);
    ~DeferredLighting();

    void SetPerFrameDeferredConstants(Camera* camera, const DirectX::XMFLOAT4* clearColour);
    void SetupMainPass(Texture* depthStencilTexture);
    void ApplyLighting(Texture* defaultTargetView, Texture* depthStencilTexture);

    void SetDeferredLights(const Light* lights, const size_t numLights); // TODO: fix decl order

    Texture* GetNormal() { return m_targetNormal; }

private:
    // see cbPerFrame in DeferredLightingVertex.hlsl
    struct DeferredLightingVertexConstantBuffer
    {
        DirectX::XMMATRIX   m_matInvProjection;
    };

    // see cbPerFrame in DeferredLightingPixel.hlsl
    struct DeferredLightingPixelConstantBuffer
    {
        DirectX::XMFLOAT2   m_depthPlanes;
        float               m_viewZ;
        DirectX::XMMATRIX   m_matInvProjection;
    };

    // see cbPerFrame inClearPixelShader.hlsl
    struct ClearPixelConstantBuffer
    {
        DirectX::XMVECTOR   m_clearColour;
    };

    Device* m_device;

    Texture* m_targetDiffuse;
    Texture* m_targetSpecular;
    Texture* m_targetNormal;
    Texture* m_targetLinearDepth;
#ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    Texture* m_targetPosition1;
    Texture* m_targetPosition2;
#endif

    TextureSampler* m_textureSampler;

    ConstantBuffer* m_lightingVertexConstantBuffer;
    ConstantBuffer* m_lightingPixelConstantBuffer;
    Camera* m_lightingCamera;

    enum LightingPixelShaders
    {
        LightingPixelShader_Global,
        LightingPixelShader_SingleDirectional,
        LightingPixelShader_SinglePoint,

        num_LightingPixelShader
    };

    VertexShader* m_lightingVertexShader;
    PixelShader* m_lightingPixelShader[num_LightingPixelShader];
    VertexBuffer* m_lightingVertexBuffer;

    LightingConfig m_pixelShaderLightingConfig[num_LightingPixelShader];

    PixelShader* m_clearPixelShader;
    ConstantBuffer* m_clearPixelConstantBuffer;

    DepthStencilState* m_backgroundClearDepthStencilState;
    DepthStencilState* m_mainSceneDepthStencilState;
    DepthStencilState* m_lightingDepthStencilState;

    BlendState* m_additiveBlend;

    static const size_t MaxDeferredLights = 256;
    Light m_deferredLights[MaxDeferredLights];
    size_t m_numDeferredLights;
};
