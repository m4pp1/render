#pragma once
#include "stdafx.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Base/State/BlendState.h"

class Device;
class VertexBuffer;
class VertexShader;
class PixelShader;
struct MaterialSetup;
class Material;
class PipelineState;

class UnitSphere
{
public:
    static float* CreateSphereVertices(int ySteps, int xSteps, const bool hemisphere, size_t& numVertices, bool includeUV0, size_t& structSize);

    UnitSphere(
        Device* device,
        const RasteriserStateSetup& rsSetup,
        const DepthStencilStateSetup& dsSetup,
        const BlendStateSetup& bsSetup,
        int ySteps, int xSteps, const bool hemisphere, 
        const bool inGBufferPass, 
        const bool hasTexCoord,
        const MaterialSetup* materialSetup, 
        std::vector<std::string>* defines = nullptr,
        const char* vertShaderFilename = nullptr,
        const char* fragShaderFilename = nullptr);
    ~UnitSphere();

    Material* GetMaterial() { return m_material; }
    void Render(Device* device, const DirectX::XMMATRIX& matrix);

private:
    Material* m_material;
    PipelineState* m_pipeline;

    VertexBuffer* m_vertexBuffer;

    //VertexShader* m_vertexShader;
    //PixelShader* m_pixelShader;
    size_t m_numVertices;
};
