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
    Water(Device* device, Texture* heightTexture, Texture* roughnessTexture);
    ~Water();

    void Update(const float dt);
    void Render(Device* device);

    void RebuildAllShaders(Device* device);

private:
    struct Vertex
    {
        DirectX::XMFLOAT3   m_pos;
        DirectX::XMFLOAT2   m_uv;
    };

    struct VertexCB
    {
        float       m_seaLevel;
        float       m_amplitude;
        float       m_frequency;
        float       m_roughFrequency;
        float       m_time;
        float       m_tiling;
        float       m_roughnessBoost;
        float       m_opacityControl;
        float       m_opacityBoost;
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct PixelCB
    {
        DirectX::XMFLOAT3   m_colourMul;
        float               m_padding;
        DirectX::XMFLOAT3   m_specularRGB;
        float               m_specularPower;
        float               m_inlandLumBoost;
    };

private:
    static int m_subDiv;

    Texture*        m_heightTexture;
    Texture*        m_waterTexture;
    Texture*        m_roughnessTexture;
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
