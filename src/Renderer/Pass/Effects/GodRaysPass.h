#pragma once
#include "stdafx.h"
#include "Renderer/Pass/Pass.h"

class GodRaysPass : public Pass
{
public:
    GodRaysPass();

    void SetSunVars(const DirectX::XMFLOAT3& sunPosition, const float sunRadius) { m_sunPosition = sunPosition; m_sunRadius = sunRadius; }

protected:
    void GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups);
    void Begin(Device* device);

private:
    void UpdateOcclusionConstantBuffer(Device* device);
    void UpdateOcclusionVertexBuffer(const DirectX::XMMATRIX& viewProj, const float cameraAspect);
    void UpdateGlowConstantBuffer(const DirectX::XMMATRIX& viewProj);

    VertexData          m_buildOcclusionVertexData;
    Vertex              m_buildOcclusionVertices[4];

    struct MaskConstantBufferData
    {
        DirectX::XMFLOAT2       m_screenSize;
    };
    UniformData                 m_maskUB;
    MaskConstantBufferData      m_maskCB;

    struct GlowPixelConstantBufferData
    {
        DirectX::XMFLOAT2   m_sunPositionScreen;
        float               m_exposure;
        float               m_padding;
        DirectX::XMFLOAT3   m_colour;
    };

    DirectX::XMFLOAT3   m_sunPosition;
    float               m_sunRadius;

    UniformData                 m_glowUB;
    GlowPixelConstantBufferData m_glowCB;
    float                       m_sunGlareScale;
};
