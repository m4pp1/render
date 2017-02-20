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

class Terrain : public TweakClass
{
public:
    Terrain(Device* device, const char* textureFilename);
    ~Terrain();

    void Render(Device* device);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

private:
    void RebuildPixelConstantBuffer();

    static float m_scale;
    static float m_normalScale;
    static float m_heightScale;
    static int m_subDiv;

    struct Vertex
    {
        DirectX::XMFLOAT3   m_pos;
        DirectX::XMFLOAT2   m_uv;
    };

    struct VertexCB
    {
        float               m_scale;
        float               m_normalScale;
        float               m_pixelSize;
    };

    Texture*        m_heightMap;
    TextureSampler* m_heightMapSampler;

    Texture*        m_colourMap;

    VertexShader*   m_vertexShader;
    PixelShader*    m_pixelShader;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    ConstantBuffer* m_vertexConstantBuffer;
};