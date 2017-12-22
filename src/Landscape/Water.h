#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"

class Device;
class Camera;
class Texture;
class TextureSampler;
class VertexShader;
class PixelShader;
class VertexBuffer;
class IndexBuffer;
class ConstantBuffer;
class RasteriserState;
class BlendState;
class ShaderCodeSetup;

class Water : public TweakClass
{
public:
    Water(Device* device, const char* seaMask);
    ~Water();

    void SetReflectionTexture(Texture* texture);
    void SetReflectionCamera(Device* device, DirectX::XMMATRIX worldMatrix, Camera* camera);

	void Update(const float dt);
	void Render(Device* device, const DirectX::XMMATRIX& matrix, Texture* target);

    void RebuildAllShaders(Device* device);

    float GetSeaLevel() const;

private:
    struct Vertex
    {
        DirectX::XMFLOAT3   m_pos;
        DirectX::XMFLOAT2   m_uv;
    };

    static const int NumWaterLayer = 2;

    struct VertexCB
    {
        DirectX::XMFLOAT4   m_waterVars[NumWaterLayer];

        float               m_seaLevel;
        float               m_amplitude;
        float               m_time;
        float               m_tiling;
        float               m_roughnessBoost;
        DirectX::XMFLOAT2   m_pixelSize;
        float               m_waterNormalY;
    };

    struct RefractionPixelCB
    {
        DirectX::XMFLOAT3   m_colourMul;
        float               m_padding;
        DirectX::XMFLOAT3   m_specularRGB;
        float               m_specularPower;
        float               m_inlandLumBoost;
        DirectX::XMFLOAT2   m_oneOverScreenSize;
        float               m_refractScale;
        float               m_distScaleDiv;
    };

    struct ReflectionPixelCB
    {
        float               m_fresnelScale;
        float               m_fresnelBias;
        float               m_fresnelPower;
    };

    struct ReflectionVertexCB
    {
        DirectX::XMMATRIX   m_reflectionMatrix;
    };

private:
    void            AddLightingDefines(ShaderCodeSetup& setup);

    static int m_subDiv;

    Texture*        m_roughnessTexture;
    Texture*        m_linearDepth;
    Texture*        m_waterTexture;
    Texture*        m_waterNormal;
    Texture*        m_reflectionTexture;
    TextureSampler* m_sampler;
    
    VertexShader*   m_vertexShader;
    PixelShader*    m_refractionPixelShader;
    PixelShader*    m_reflectionPixelShader;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    ConstantBuffer* m_vertexReflectionConstantBuffer;
    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_refractionPixelConstantBuffer;
    ConstantBuffer* m_reflectionPixelConstantBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    VertexCB        m_vertexCBCopy;
    RefractionPixelCB         m_refractionPixelCBCopy;
    ReflectionPixelCB         m_reflectionPixelCBCopy;

    RasteriserState*m_rasteriserState;
    BlendState*     m_refractionBlendState;
    BlendState*     m_reflectionBlendState;
};
