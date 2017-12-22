#include "stdafx.h"
#include "Landscape/Terrain.h"

#include "Texture/TextureSampler.h"
#include "Texture/TextureManager.h"
#include "Device.h"

#include "Shader/ShaderCode.h"
#include "Shader/ShaderCodeSetup.h"
#include "Shader/VertexShader.h"
#include "Shader/PixelShader.h"
#include "Buffer/VertexLayout.h"
#include "Buffer/VertexLayoutSetup.h"
#include "Buffer/VertexBuffer.h"
#include "Buffer/IndexBuffer.h"
#include "Texture/Texture.h"

#include "State/RasteriserState.h"
#include "State/BlendState.h"
#include "Buffer/ConstantBuffer.h"
#include "DebugUtil/Text.h"
#include "System/FileSystem.h"
#include "Water.h"

int Water::m_subDiv = 128;

Water::Water(Device * device, const char* seaMask)
    :   m_reflectionTexture(NULL)
{
    // probably this could be lower resolution
    m_linearDepth = device->CreateRenderTarget(ResourceName("LinearDepth"), device->GetWidth(), device->GetHeight(), Device::RenderTargetFormat_R_Float);

    // textures
    FileSystem::PushCWD("terrain");
    m_roughnessTexture = TextureManager::Load(seaMask, false, true);
    m_waterTexture = TextureManager::Load("seamless-water-texture-animation-design-ideas-1.dds", false, false);
    m_waterNormal = TextureManager::Load("water-normalmap.bmp", false, true);
    FileSystem::PopCWD();

    // samplers
    TextureSamplerSetup samplerSetup;
    m_sampler = device->CreateTextureSampler(samplerSetup);

    // states
    RasteriserStateSetup setup;
    setup.m_cullMode = CullMode_Back;
    setup.m_wireframe = true;
    m_rasteriserState = device->CreateRasteriserState(ResourceName("waterWireframeRS"), setup);

    BlendStateSetup bsSetup;
    bsSetup.AlphaBlend = true;
    m_blendState = device->CreateBlendState(ResourceName("WaterBS"), bsSetup);

    // shaders
    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "WaterVertex.hlsl", true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "WaterPixel.hlsl", true);

    pixelSetup.AddDefine("LIGHTING", "1");
    pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");
    pixelSetup.AddDefine("DIFFUSE_LIGHTING", "1");
    pixelSetup.AddDefine("SPECULAR_LIGHTING", "1");

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Vertex));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_pixelShader = device->CreatePixelShader(pixelShaderCode.get());

    // vertex buffer
    size_t numVertices = (m_subDiv + 1) * (m_subDiv + 1);
    Vertex* vertices = new Vertex[numVertices];
    Vertex* v = vertices;
    for (size_t z = 0; z <= m_subDiv; ++z)
    {
        for (size_t x = 0; x <= m_subDiv; ++x)
        {
            float uf = (float)x / (float)m_subDiv;
            float vf = (float)z / (float)m_subDiv;

            float xf = uf - 0.5f;
            float zf = vf - 0.5f;

            v->m_pos = DirectX::XMFLOAT3(xf, 0.0f, zf);

            v->m_uv = DirectX::XMFLOAT2(uf, 1.0f - vf);

            v++;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("WaterVB"), vertices, (UINT)layout->GetStructSize(), (UINT)numVertices, layout.get(), true);
    m_numVertices = numVertices;

    delete[] vertices;

    // index buffer
    size_t numIndices = ((m_subDiv + 1) * 2 + 2) * (m_subDiv);
    UINT32* indices = new UINT32[numIndices];
    UINT32* iptr = indices;
    int i = 0;
    for (int z = 0; z <= m_subDiv - 1; ++z)
    {
        for (int x = 0; x <= m_subDiv; ++x, ++i)
        {
            *iptr++ = i;
            *iptr++ = i + (m_subDiv + 1);
        }

        // degenerates
        *iptr++ = (i - 1) + (m_subDiv + 1); // last vertex of first row
        *iptr++ = i; // first vertex of second row
    }

    m_indexBuffer = device->CreateIndexBuffer(ResourceName("WaterIB"), indices, (UINT)numIndices);
    m_numIndices = numIndices;

    delete[] indices;

    //
    m_vertexReflectionConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterReflVCB"), NULL, sizeof(ReflectionVertexCB), true);

    // vertex constant buffer
    m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterVCB"), NULL, sizeof(VertexCB), true);

    m_vertexCBCopy.m_seaLevel = 0.16f;
    m_vertexCBCopy.m_amplitude = 10.0f;
    m_vertexCBCopy.m_time = 0.0f;
    m_vertexCBCopy.m_tiling = 30.0f;
    m_vertexCBCopy.m_roughnessBoost = 0.29f;
    m_vertexCBCopy.m_pixelSize.x = 1.0f / m_subDiv;
    m_vertexCBCopy.m_pixelSize.y = 1.0f / m_subDiv;
    m_vertexCBCopy.m_waterNormalY = 1.16f;
    // tile
    m_vertexCBCopy.m_waterVars[0].x = 4.0f;
    m_vertexCBCopy.m_waterVars[1].x = 1.75f;
    if (NumWaterLayer > 2) 
        m_vertexCBCopy.m_waterVars[2].x = 0.05f;
    // ampl
    m_vertexCBCopy.m_waterVars[0].y = 0.85f;
    m_vertexCBCopy.m_waterVars[1].y = 0.5f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars[2].y = 0.2f;
    // speed
    m_vertexCBCopy.m_waterVars[0].z = 0.03f;
    m_vertexCBCopy.m_waterVars[1].z = 0.02f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars[2].z = 0.01f;

    // pixel constant buffer
    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterPCB"), NULL, sizeof(PixelCB), true);

    m_pixelCBCopy.m_colourMul = DirectX::XMFLOAT3(0.21f, 0.38f, 0.71f);
    m_pixelCBCopy.m_specularRGB = DirectX::XMFLOAT3(0.05f, 0.05f, 0.02f);
    m_pixelCBCopy.m_specularPower = 1000.0f;
    m_pixelCBCopy.m_inlandLumBoost = 0.7f;
    m_pixelCBCopy.m_oneOverScreenSize = DirectX::XMFLOAT2(1.0f / device->GetWidth(), 1.0f / device->GetHeight());
    m_pixelCBCopy.m_refractScale = 20.0f;
    m_pixelCBCopy.m_distScaleDiv = 0.2f;
    m_pixelCBCopy.m_fresnelScale = 0.1f;
    m_pixelCBCopy.m_fresnelBias = 0.2f;
    m_pixelCBCopy.m_fresnelPower = 5.0f;

    // tweakables
    RegisterRangedFloat ("Landscape.Water.Texture.SeaTexTiling", m_vertexCBCopy.m_tiling, 0.0f, 10.0f);
    RegisterRangedFloat3("Landscape.Water.Texture.ColourMul", m_pixelCBCopy.m_colourMul, TweakClass::AxisType_RGB, 0, 1);
    RegisterRangedFloat3("Landscape.Water.Texture.SpecColour", m_pixelCBCopy.m_specularRGB, TweakClass::AxisType_RGB, 0, 1);
    RegisterRangedFloat ("Landscape.Water.Texture.SpecPower", m_pixelCBCopy.m_specularPower, 0, 1000.0f);

    RegisterRangedFloat("Landscape.Water.Roughness.Amplitude", m_vertexCBCopy.m_amplitude, 0.0f, 40.0f);
    RegisterRangedFloat("Landscape.Water.Roughness.RoughBoost", m_vertexCBCopy.m_roughnessBoost, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Water.Roughness.WaterNormalY", m_vertexCBCopy.m_waterNormalY, 0.0f, 2.0f);
    for (int i = 0; i < NumWaterLayer; ++i)
    {
        char a[256];

        sprintf_s(a, "Landscape.Water.Roughness.Tile[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars[i].x, 0.0f, 1.0f);

        sprintf_s(a, "Landscape.Water.Roughness.Ampl[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars[i].y, 0.0f, 1.0f);

        sprintf_s(a, "Landscape.Water.Roughness.Speed[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars[i].z, 0.0f, 0.1f);
    }

    RegisterRangedFloat("Landscape.Water.SeaLevel", m_vertexCBCopy.m_seaLevel, 0.0f, 10.0f);
    RegisterRangedFloat("Landscape.Water.RefractScale", m_pixelCBCopy.m_refractScale, 0, 30.0f);
    RegisterRangedFloat("Landscape.Water.DistScaleDiv", m_pixelCBCopy.m_distScaleDiv, 0, 1.0f);

    RegisterRangedFloat("Landscape.Water.FresnelScale (used to scale additive reflection effect)", m_pixelCBCopy.m_fresnelScale, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.FresnelBias (base fresnel, to add)", m_pixelCBCopy.m_fresnelBias, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.FresnelPower (power to raise fresnel effect too)", m_pixelCBCopy.m_fresnelPower, 0, 10.0f);
}

Water::~Water()
{
    delete m_vertexReflectionConstantBuffer;
    delete m_vertexConstantBuffer;
    delete m_pixelConstantBuffer;

    delete m_vertexShader;
    delete m_pixelShader;

    delete m_vertexBuffer;
    delete m_indexBuffer;

    delete m_rasteriserState;
    delete m_blendState;

    TextureManager::Free(m_waterTexture);
    TextureManager::Free(m_waterNormal);
    delete m_sampler;

    delete m_linearDepth;

    TextureManager::Free(m_roughnessTexture);
}

void Water::SetReflectionTexture(Texture* texture)
{
    m_reflectionTexture = texture;
}

void Water::SetReflectionCamera(Device* device, DirectX::XMMATRIX worldMatrix, Camera* camera)
{
    ReflectionVertexCB* vcb = (ReflectionVertexCB*)device->Map(m_vertexReflectionConstantBuffer);
    vcb->m_reflectionMatrix = device->BuildWorldViewProjectionMatrix(worldMatrix, camera);
    device->Unmap(m_vertexReflectionConstantBuffer);
}

void Water::Update(const float dt)
{
    m_vertexCBCopy.m_time += dt;
}

void Water::Render(Device * device, const DirectX::XMMATRIX& matrix, Texture* source, Texture* target)
{
    ScopedDebugEvent marker(device, "Water");

    // prepare linear depth texture
    {
        ScopedDebugEvent marker(device, "LinearDepth");

        Texture* mrt[] = { m_linearDepth };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetPixelShaderResource(0, device->GetDepthStencilTexture(), m_sampler);
        device->RenderFullScreenShader(Device::FullScreenShader_LineariseDepth);
    }

    // hack: we need to fill areas not covered by water geometry
    {
        ScopedDebugEvent marker(device, "CopyBG");

        device->ClearShaderResources(); // warning fix
        Texture* mrt[] = { target };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetPixelShaderResource(0, source, m_sampler);
        device->RenderFullScreenShader(Device::FullScreenShader_Copy);
    }

    {
        ScopedDebugEvent marker(device, "WaterGeom");
        // set targets
        device->ClearShaderResources(); // warning fix
        Texture* mrt[] = { target, device->GetDeferredNormalsTexture() };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), device->GetDepthStencilTexture());

        device->SetPerObjectConstants(matrix);

        //device->PushRasteriserState(m_rasteriserState);
        device->PushBlendState(m_blendState);

        VertexCB* vcb = (VertexCB*)device->Map(m_vertexConstantBuffer);
        memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
        device->Unmap(m_vertexConstantBuffer);

        PixelCB* pcb = (PixelCB*)device->Map(m_pixelConstantBuffer);
        memcpy(pcb, &m_pixelCBCopy, sizeof(m_pixelCBCopy));
        device->Unmap(m_pixelConstantBuffer);

        // tbh, if we're copying in the buffers each frame then having an extra CB is a bit pointless
        device->SetVertexConstantBuffer(Device::VertexConstantBufferID_Reflection, m_vertexReflectionConstantBuffer);

        device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);
        device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

        device->SetVertexShader(m_vertexShader);
        device->SetPixelShader(m_pixelShader);

        device->SetVertexBuffer(m_vertexBuffer);

        device->SetVertexShaderResource(1, m_roughnessTexture, m_sampler);

        device->SetPixelShaderResource(0, m_waterTexture, m_sampler);
        device->SetPixelShaderResource(1, source, m_sampler);
        device->SetPixelShaderResource(2, m_linearDepth, m_sampler);
        device->SetPixelShaderResource(3, m_reflectionTexture, m_sampler);

        device->SetVertexShaderResource(2, m_waterNormal, m_sampler); // move to landscape?

        device->SetIndexBuffer(m_indexBuffer);

        device->SetTopology(Device::Topology_TriStrip);
        device->DrawIndexed((UINT)m_numIndices, 0, 0);

        device->PopBlendState();
        //device->PopRasteriserState();
    }

    //

    char a[64];
    sprintf_s(a, "time: %.02f", m_vertexCBCopy.m_time);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}

void Water::RebuildAllShaders(Device* device)
{
    device->RecompileShaders(&m_vertexShader, &m_pixelShader);
}

float Water::GetSeaLevel() const
{
    return m_vertexCBCopy.m_seaLevel;
}