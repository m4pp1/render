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

    enum BlendTextures
    {
        BlendTexture_Sand,
        BlendTexture_Grass,
        BlendTexture_Rock,
        BlendTexture_Snow,

        num_BlendTexture
    };

    static float m_scale;
    static float m_normalScale;
    static float m_heightScale;
    static float m_textureTiling[num_BlendTexture];
    static int m_subDiv;
    static float m_forceRockAngle;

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
        float               m_padding;
        float               m_textureTiling[num_BlendTexture];
    };

    struct PixelCB
    {
        float               m_forceRockAngle;
    };

    Texture*        m_heightMap;
    TextureSampler* m_heightMapSampler;

    Texture*        m_colourMap;

    static const char*  m_blendTextureFilename[num_BlendTexture];
    Texture*            m_blendTexture[num_BlendTexture];
    TextureSampler*     m_blendSampler;

    VertexShader*   m_vertexShader;
    PixelShader*    m_pixelShader;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_pixelConstantBuffer;
};