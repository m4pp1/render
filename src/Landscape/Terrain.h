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
    Terrain(Device* device, Texture* heightTexture, Texture* roughnessTexture);
    ~Terrain();

    void Render(Device* device);

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

    void RebuildAllShaders(Device* device);

private:
    void RebuildPixelConstantBuffer();

    enum BlendTextures
    {
        BlendTexture_Sand,
        BlendTexture_Grass,
        BlendTexture_Rock,
        BlendTexture_Snow,
        BlendTexture_Mud,

        num_BlendTexture
    };

    static int m_subDiv;

    struct Vertex
    {
        DirectX::XMFLOAT3   m_pos;
        DirectX::XMFLOAT2   m_uv;
    };

    struct VertexCB
    {
        float               m_pixelSize;
        float               m_padding;
        float               m_textureTiling[num_BlendTexture];
    };

    struct PixelCB
    {
        float               m_forceRockAngle;
        DirectX::XMFLOAT3   m_mudNoiseTiling;
    };

    Texture*        m_waterTexture;
    Texture*        m_heightTexture;
    Texture*        m_roughnessTexture;
    TextureSampler* m_heightMapSampler;

    static const char*  m_blendTextureFilename[num_BlendTexture];
    Texture*            m_blendTexture[num_BlendTexture];
    TextureSampler*     m_blendSampler;
    Texture*            m_noise;

    VertexShader*   m_vertexShader;
    PixelShader*    m_pixelShader;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    ConstantBuffer* m_vertexConstantBuffer;
    ConstantBuffer* m_pixelConstantBuffer;

    VertexCB        m_vertexCBCopy;
    PixelCB         m_pixelCBCopy;
};