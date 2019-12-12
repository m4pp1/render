#include "stdafx.h"
#pragma once

#include "Renderer/Pass/Pass.h" // temp?
#include "Tweak/TweakClass.h"

class Device;
class Camera;
class Texture;
class TextureSampler;
//class VertexShader;
//class PixelShader;
class VertexBuffer;
class IndexBuffer;
//class ConstantBuffer;
class RasteriserState;
//class BlendState;
class ShaderCodeSetup;
class PipelineState;
class Material;

class WaterPass : public Pass
{
public:
    WaterPass(Device* device);
    ~WaterPass();

	void LandscapeUpdate(Device* device, const float dt, const DirectX::XMMATRIX& landscapeMatrix);
    float GetSeaLevel() const;

protected:
    // PostProcess interface
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void Render(Device* device, const RenderData& renderData);

    enum PassID
    {
        PassID_Refraction,
        PassID_Reflection,
    };

    UniformData m_VertUB;
    UniformData m_refractionFragUB;
    UniformData m_reflectionFragUB;

private:
    void RenderRefraction(Device* device) const;
    void RenderReflection(Device* device) const;

    struct Vertex
    {
        DirectX::XMFLOAT3   m_pos;
        DirectX::XMFLOAT2   m_uv;
    };

    static const int NumWaterLayer = 2;

    struct WaterLayer
    {
        float               m_tile;
        float               m_ampl;
        float               m_speedU;
        float               m_speedV;
    };

    struct WaterVars
    {
        WaterLayer          m_waterLayer[NumWaterLayer];
        float               m_amplitude;
        float               m_time;
        float               m_roughnessBoost;
        float               m_waterNormalY;
    };

    struct VertexCB
    {
        DirectX::XMMATRIX   m_reflectionMatrix;         // moved from ReflectionVertexCB
        WaterVars           m_waterVars;

        float               m_seaLevel;
        float               m_tiling;
        DirectX::XMFLOAT2   m_pixelSize;
    };

    struct WaterNormalFragment
    {
        WaterVars           m_waterVars;
        DirectX::XMMATRIX   m_modelMatrix;
    };

    struct RefractionPixelCB
    {
        WaterNormalFragment m_waterNormalFragment;

        DirectX::XMFLOAT3   m_colourMul;
        float               m_padding;

        DirectX::XMFLOAT3   m_specularRGB;
        float               m_specularPower;

        float               m_inlandLumBoost;
        DirectX::XMFLOAT2   m_oneOverScreenSize;
        float               m_refractScale;
        float               m_distScaleDiv;

        float               m_waterBlendBias;
        DirectX::XMFLOAT3   m_padding2;
    };

    struct ReflectionPixelCB
    {
        WaterNormalFragment m_waterNormalFragment;

        float               m_reflectScale;
        float               m_fresnelBias;
        float               m_fresnelPower;
        float               m_padding;
        DirectX::XMFLOAT2   m_oneOverScreenSize;
    };

    //struct ReflectionVertexCB
    //{
    //};

private:
    void            AddLightingDefines(ShaderCodeSetup& setup);

    static int m_subDiv;

    //Texture*        m_roughnessTexture;
    //Texture*        m_linearDepth;
    //Texture*        m_waterTexture;
    //Texture*        m_waterNormal;
    //Texture*        m_backgroundTexture;
    //TextureSampler* m_sampler;
    
    //VertexShader*   m_vertexShader;
    //PixelShader*    m_refractionPixelShader;
    //PixelShader*    m_reflectionPixelShader;
    //PipelineState*  m_refractionPipeline;
    //PipelineState*  m_reflectionPipeline;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    //ConstantBuffer* m_vertexReflectionConstantBuffer;
    //ConstantBuffer* m_vertexConstantBuffer;
    //ConstantBuffer* m_refractionPixelConstantBuffer;
    //ConstantBuffer* m_reflectionPixelConstantBuffer;
    //Material*       m_reflectionMaterial;
    //Material*       m_refractionMaterial;

    size_t          m_numVertices;
    size_t          m_numIndices;

    VertexCB        m_vertexCBCopy;
    RefractionPixelCB         m_refractionPixelCBCopy;
    ReflectionPixelCB         m_reflectionPixelCBCopy;

    //RasteriserState*m_rasteriserState;
    //BlendState*     m_reflectionBlendState;

    DirectX::XMMATRIX m_landscapeMatrix;
};
