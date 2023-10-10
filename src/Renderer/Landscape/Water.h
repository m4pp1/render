#include "stdafx.h"
#pragma once

#include "Renderer/Pass/Base/GraphNode.h"
#include "Tweak/TweakClass.h"

class Device;
class Camera;
class Texture;
class TextureSampler;
class VertexBuffer;
class IndexBuffer;
class RasteriserState;
struct ShaderCodeSetup;
class PipelineState;
class Material;
class ConfigFile;

struct WaterTextures;

class WaterGraphNode : public GraphNode
{
public:
    WaterGraphNode(Device* device, const ConfigFile& config, const bool hasReflectPass, const bool halfResolution);
    ~WaterGraphNode();

	void LandscapeUpdate(Device* device, const float dt, const glm::matrix& landscapeMatrix);

    void SetSeaLevel(float seaLevel) { m_vertexCBCopy.m_seaLevel = seaLevel; }
    float GetSeaLevel() const { return m_vertexCBCopy.m_seaLevel; }
    const bool HasReflectPass() const { return m_hasReflectPass; }

    struct BuilderConfig
    {
        std::string m_roughnessMask;
        std::string m_surface;
        std::vector<std::string> m_normalMaps;
        std::string m_normalMap;
    };

protected:
    // Pass interface
    void Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams) override;
    void Attach(Device* device) override { UpdateScreenSize(device); }
    void RenderSubPass(Device* device, const RenderData& renderData) override;

    enum PassID
    {
        PassID_Refraction,
        PassID_Reflection,
    };

    UniformData m_VertUB;
    UniformData m_refractionFragUB;
    UniformData m_reflectionFragUB;

private:
    void UpdateScreenSize(Device* device);
    void RenderRefraction(Device* device) const;
    void RenderReflection(Device* device) const;

    struct Vertex
    {
        glm::vec3           m_pos;
        glm::vec2           m_uv;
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
        glm::matrix         m_reflectionMatrix;         // moved from ReflectionVertexCB
        WaterVars           m_waterVars;

        float               m_seaLevel;
        float               m_tiling;
        glm::vec2           m_pixelSize;
    };

    struct WaterNormalFragment
    {
        WaterVars           m_waterVars;
        glm::matrix         m_modelMatrix;
    };

    struct RefractionPixelCB
    {
        WaterNormalFragment m_waterNormalFragment;

        glm::vec3           m_colourMul;
        float               m_padding;

        glm::vec3           m_specularRGB;
        float               m_specularPower;

        glm::vec2           m_oneOverScreenSize;
        float               m_inlandLumBoost;
        float               m_refractScale;
        float               m_distScaleDiv;

        float               m_waterBlendBias;
        glm::vec3           m_padding2;
    };

    struct ReflectionPixelCB
    {
        WaterNormalFragment m_waterNormalFragment;

        float               m_reflectScale;
        float               m_fresnelBias;
        float               m_fresnelPower;
        float               m_padding;
        glm::vec2           m_oneOverScreenSize;
    };

private:
    static int m_subDiv;

    VertexBuffer*	m_vertexBuffer;
    IndexBuffer*    m_indexBuffer;

    size_t          m_numVertices;
    size_t          m_numIndices;

    VertexCB        m_vertexCBCopy;
    RefractionPixelCB         m_refractionPixelCBCopy;
    ReflectionPixelCB         m_reflectionPixelCBCopy;

    BuilderConfig   m_builderConfig;

    glm::matrix     m_landscapeMatrix;
    bool            m_hasReflectPass;
    bool            m_halfResolutionTarget;
    bool            m_halfResolutionDepthBuffer;
};
