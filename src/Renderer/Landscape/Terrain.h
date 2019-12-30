#include "stdafx.h"
#pragma once

#include "Tweak/TweakClass.h"
#include "RenderAPI/Base/State/PipelineState.h"

#define TERRAIN_DYNAMIC_BLENDS // blend values can be tweaked (debug)

//#define CPU_TERRAIN // generate normal on cpu
//#define CPU_BLEND   // generate blend values on cpu, note: is a per-vertex blend
//#define NON_DEPENDANT_READS // slows down

class Device;
//class Texture;
//class TextureSampler;
//class VertexShader;
//class PixelShader;
class VertexBuffer;
class IndexBuffer;
//class ConstantBuffer;
class Material;
class PipelineState;

class Terrain : public TweakClass
{
public:
    Terrain(Device* device, const char* heightMap);
    ~Terrain();

    void LandscapeUpdate(float seaLevel);
    void Render(Device* device, const DirectX::XMMATRIX& matrix, bool seaClip) const;

    virtual void TweakEventRaised(int id) { RebuildPixelConstantBuffer(); }

    void RebuildAllShaders(Device* device);

private:
    void RebuildPixelConstantBuffer();

    //enum VertMaterialSlot
    //{
    //    VertMaterialSlot_Height,
    //};
    //
    //enum FragMaterialSlot
    //{
    //    FragMaterialSlot_DiffuseArray,
    //    FragMaterialSlot_NormalArray,
    //    FragMaterialSlot_Noise,
    //};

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
        #ifdef CPU_TERRAIN
        DirectX::XMFLOAT3   m_normal;
        #ifdef CPU_BLEND
        BYTE                m_blend[4];
        #endif
        #endif
    };

    struct VertexCB
    {
        DirectX::XMFLOAT4   m_clipPlane;
        float               m_pixelSize;
        float               m_textureTiling[num_BlendTexture];
        DirectX::XMMATRIX   m_tangentMatrix;
        DirectX::XMMATRIX   m_binormalMatrix;
    };

    struct PixelCB
    {
        float               m_forceRockAngle;
        DirectX::XMFLOAT3   m_mudNoiseTiling;
        float               m_normalMapInfluence;
        float               m_normalZBias;
        float               m_normalZFalloff;
#ifdef TERRAIN_DYNAMIC_BLENDS
        float               m_startSand;
        float               m_startGrass;
        float               m_startRock;
        float               m_startSnow;
#endif
    };

    //Texture*        m_heightTexture;
    //TextureSampler* m_heightMapSampler;

    //Texture*            m_blendTextureArray;
    //Texture*            m_normalTextureArray;
    //TextureSampler*     m_blendSampler;
    //Texture*            m_noise;

    //VertexShader*   m_vertexShader;
    //PixelShader*    m_pixelShader;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    //ConstantBuffer* m_vertexConstantBuffer;
    //ConstantBuffer* m_pixelConstantBuffer;

    enum MaterialID
    {
        Material_NoGroundClip,  // potentially we could have a version without CLIPPING defined, would require two pipelines
        Material_SeaGroundClip,

        num_MaterialID
    };

    Material*       m_material;
    PipelineState*  m_pipeline;
    PipelineStateVariant    m_clippingPipelineVariant;

    VertexCB        m_vertexCBCopy;
    PixelCB         m_pixelCBCopy;

    float           m_seaLevel;
};