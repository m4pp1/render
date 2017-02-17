#include "stdafx.h"
#pragma once

class Device;
class Texture;
class TextureSampler;
class VertexShader;
class PixelShader;
class VertexBuffer;
class IndexBuffer;
class ConstantBuffer;

class Terrain
{
public:
    Terrain(Device* device, const char* textureFilename);
    ~Terrain();

    void Render(Device* device);

private:
    static float m_scale;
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