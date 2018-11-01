#include "stdafx.h"
#pragma once

#include "RenderAPI/Core/Light/LightingConfig.h"
#include "RenderAPI/Core/Light/Light.h" // TODO: remove?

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
class RasteriserState;
class Texture;
class FullScreenEffect;

class DeferredLighting
{
public:
    DeferredLighting(Device* device, const LightingConfig& lightingConfig, const int width, const int height);
    ~DeferredLighting();

    void RebuildShaders(Device* device);

    void SetPerFrameDeferredConstants(Camera* camera, const DirectX::XMFLOAT4* clearColour);
    void SetupMainPass(Texture* depthStencilTexture);
    void ApplyLighting(Texture* lightTarget, Texture* depthStencilTexture);

    void SetDeferredLights(const Light* lights, const size_t numLights); // TODO: fix decl order

    Texture* GetDiffuse() { return m_targetDiffuse; }
    Texture* GetNormal() { return m_targetNormal; }

private:
    // see cbPerFrame in DeferredLightingVertex.hlsl
    struct DeferredLightingVertexConstantBuffer
    {
        DirectX::XMMATRIX   m_matInvProjection;
        DirectX::XMMATRIX   m_matWorldView;
        DirectX::XMMATRIX   m_matProjection;
    };

    // see cbPerFrame in DeferredLightingPixel.hlsl
    struct DeferredLightingPixelConstantBuffer
    {
        DirectX::XMMATRIX   m_matInvProjection;
    };

    static DirectX::XMFLOAT3 s_quadVertexBuffer[4];

    Device* m_device;

    Texture* m_targetDiffuse;
    Texture* m_targetSpecular;
    Texture* m_targetNormal;
    // DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    Texture* m_targetPosition1;
    Texture* m_targetPosition2;

    TextureSampler* m_textureSampler;

    ConstantBuffer* m_deferredLightingVertexConstantBuffer;
    ConstantBuffer* m_deferredLightingPixelConstantBuffer;
    Camera* m_lightingCamera;

    enum LightingPixelShaders
    {
        LightingPixelShader_Global,
        LightingPixelShader_SingleDirectional,
        LightingPixelShader_SinglePoint,
        LightingPixelShader_SinglePointHuge,

        num_LightingPixelShader
    };

    struct LightingShader
    {
        VertexShader* m_vertexShader;
        PixelShader* m_pixelShader;
        VertexBuffer* m_vertexBuffer;
        size_t m_numVertices;
    } m_lightingShader[num_LightingPixelShader];

    LightingConfig m_pixelShaderLightingConfig[num_LightingPixelShader];
    ConstantBuffer* m_genericLightingConstantBuffer;

    DepthStencilState* m_mainSceneDepthStencilState;
    DepthStencilState* m_unlitDepthStencilState;
    DepthStencilState* m_lightingDepthStencilState;

    BlendState* m_additiveBlend;

    BlendState* m_lightPass1BS;
    DepthStencilState* m_lightPass1DSS;
    DepthStencilState* m_lightPass2DSS;

    RasteriserState* m_lightPass1RS;
    RasteriserState* m_lightPass2RS;

    static const size_t MaxDeferredLights = 256;
    Light m_deferredLights[MaxDeferredLights];
    size_t m_numDeferredLights;
};
