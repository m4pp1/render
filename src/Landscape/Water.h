#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"

class Device;
class Texture;
class TextureSampler;
class VertexShader;
class PixelShader;
class VertexBuffer;
class IndexBuffer;
class ConstantBuffer;
class RasteriserState;
class BlendState;

class Water : public TweakClass
{
public:
    Water(Device* device);
    ~Water();

	void Update(const float dt);
	void Render(Device* device, Texture* source, Texture* target);

    void RebuildAllShaders(Device* device);

private:
    struct Vertex
    {
        DirectX::XMFLOAT3   m_pos;
        DirectX::XMFLOAT2   m_uv;
    };

    static const int NumWaterLayer = 2;

    struct VertexCB
    {
        float       m_seaLevel;
        float       m_amplitude;
        float       m_frequency;
        float       m_roughFrequency;

        float       m_roughAmplitude;
        float       m_time;
        float       m_tiling;
        float       m_roughnessBoost;

        float       m_opacityControl;
        float       m_opacityBoost;
        DirectX::XMFLOAT2   m_pixelSize;

        DirectX::XMFLOAT4   m_waterVars[NumWaterLayer];
        float       m_waterSpeed;
        float       m_waterNormalY;
    };

    struct PixelCB
    {
        DirectX::XMFLOAT3   m_colourMul;
        float               m_padding;
        DirectX::XMFLOAT3   m_specularRGB;
        float               m_specularPower;
        float               m_inlandLumBoost;
        DirectX::XMFLOAT2   m_oneOverScreenSize;
        float               m_refractScale;
        float               m_distScaleMul;
        float               m_distScaleAdd;
    };

private:
    static int m_subDiv;

    Texture*        m_waterTexture;
    Texture*        m_waterNormal;
    TextureSampler* m_sampler;
    
    VertexShader*   m_vertexShader;
    PixelShader*    m_pixelShader;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_pixelConstantBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    VertexCB        m_vertexCBCopy;
    PixelCB         m_pixelCBCopy;

    RasteriserState*m_rasteriserState;
    BlendState*     m_blendState;
};
