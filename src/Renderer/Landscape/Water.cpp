#include "stdafx.h"
#include "Renderer/Landscape/Water.h"
#include "Renderer/Landscape/Terrain.h"
#include "Renderer/View/ReflectionView.h"

#include "RenderAPI/Device.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/State/RasteriserState.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "System/FileSystem.h"

int Water::m_subDiv = 256;

Water::Water(Device * device, const char* seaMask)
{
    m_backgroundTexture = device->CreateRenderTarget(ResourceName("LinearDepth"), device->GetWidth(), device->GetHeight(), (DeviceRenderTargetFormat)ReflectionView::RenderTargetFormat);

    // probably this could be lower resolution
    m_linearDepth = device->CreateRenderTarget(ResourceName("LinearDepth"), device->GetWidth(), device->GetHeight(), DeviceRenderTargetFormat_R_Float);

    // textures
    FileSystem::PushCWD("terrain");

    TextureSetup roughnessTextureSetup;
    roughnessTextureSetup.Init(seaMask);
    roughnessTextureSetup.m_forceLinear = true;
    m_roughnessTexture = TextureManager::Load(roughnessTextureSetup);

    TextureSetup waterTextureSetup;
    waterTextureSetup.Init("seamless-water-texture-animation-design-ideas-1.dds");
    m_waterTexture = TextureManager::Load(waterTextureSetup);

    TextureSetup waterNormalTextureSetup;
    int waterLoadResult;
    waterNormalTextureSetup.Init("water 0340normal.dds"); // nb. had to texconv to png, *then* dds, or i got strange results
    waterNormalTextureSetup.m_forceLinear = true;
    m_waterNormal = TextureManager::Load(waterNormalTextureSetup, &waterLoadResult);

    FileSystem::PopCWD();

    // samplers
    TextureSamplerSetup samplerSetup;
    m_sampler = device->CreateTextureSampler(samplerSetup, m_waterTexture->GetMipLevels());

    // states
    RasteriserStateSetup setup;
    setup.m_cullMode = CullMode_Back;
    setup.m_wireframe = true;
    m_rasteriserState = device->CreateRasteriserState(ResourceName("waterWireframeRS"), setup);

    BlendStateSetup reflectBsSetup;
    reflectBsSetup.AdditiveBlend = true;
    m_reflectionBlendState = device->CreateBlendState(ResourceName("WaterReflectBS"), reflectBsSetup);

    // shaders
    ShaderCodeSetup vertexSetup(ShaderType_Vert, "WaterVertex.hlsl", true);
    ShaderCodeSetup refractionPixelSetup(ShaderType_Frag, "WaterRefractionPixel.hlsl", true);
    ShaderCodeSetup reflectionPixelSetup(ShaderType_Frag, "WaterReflectionPixel.hlsl", true);

    AddLightingDefines(refractionPixelSetup);
    AddLightingDefines(reflectionPixelSetup);

    if (waterLoadResult & Device::LoadResult_IsX2Bias)
        vertexSetup.AddDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1");

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::unique_ptr<ShaderCode> refractionPixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(refractionPixelSetup));
    std::unique_ptr<ShaderCode> reflectionPixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(reflectionPixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Vertex));

    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_refractionPixelShader = device->CreatePixelShader(refractionPixelShaderCode.get());
    m_reflectionPixelShader = device->CreatePixelShader(reflectionPixelShaderCode.get());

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
    m_vertexCBCopy.m_roughnessBoost = 0.4f;
    m_vertexCBCopy.m_pixelSize.x = 1.0f / m_subDiv;
    m_vertexCBCopy.m_pixelSize.y = 1.0f / m_subDiv;
    m_vertexCBCopy.m_waterNormalY = 1.0f;
    // tile
    m_vertexCBCopy.m_waterVars[0].x = 0.65f;
    m_vertexCBCopy.m_waterVars[1].x = 1.0f;
    if (NumWaterLayer > 2) 
        m_vertexCBCopy.m_waterVars[2].x = 0.05f;
    // ampl
    m_vertexCBCopy.m_waterVars[0].y = 0.19f;
    m_vertexCBCopy.m_waterVars[1].y = 0.1f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars[2].y = 0.2f;
    // speedu
    m_vertexCBCopy.m_waterVars[0].z =  0.01f;
    m_vertexCBCopy.m_waterVars[1].z = -0.01f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars[2].z = 0.01f;
    // speedv
    m_vertexCBCopy.m_waterVars[0].w =  0.01f;
    m_vertexCBCopy.m_waterVars[1].w = -0.01f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars[2].w = 0.01f;

    // pixel constant buffer
    m_refractionPixelConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterRefractionPCB"), NULL, sizeof(RefractionPixelCB), true);
    m_reflectionPixelConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterReflectionPCB"), NULL, sizeof(ReflectionPixelCB), true);

    m_refractionPixelCBCopy.m_colourMul = DirectX::XMFLOAT3(0.21f, 0.38f, 0.71f);
    m_refractionPixelCBCopy.m_specularRGB = DirectX::XMFLOAT3(0.05f, 0.05f, 0.02f);
    m_refractionPixelCBCopy.m_specularPower = 1000.0f;
    m_refractionPixelCBCopy.m_inlandLumBoost = 0.7f;
    m_refractionPixelCBCopy.m_oneOverScreenSize = DirectX::XMFLOAT2(1.0f / device->GetWidth(), 1.0f / device->GetHeight());
    m_refractionPixelCBCopy.m_refractScale = 20.0f;
    m_refractionPixelCBCopy.m_distScaleDiv = 0.35f;

    m_reflectionPixelCBCopy.m_reflectScale = 0.6f;
    m_reflectionPixelCBCopy.m_fresnelBias = 0.2f;
    m_reflectionPixelCBCopy.m_fresnelPower = 5.0f;

    // tweakables
    RegisterRangedFloat ("Landscape.Water.Texture.SeaTexTiling", m_vertexCBCopy.m_tiling, 0.0f, 10.0f);
    RegisterRangedFloat3("Landscape.Water.Texture.ColourMul", m_refractionPixelCBCopy.m_colourMul, TweakClass::AxisType_RGB, 0, 1);
    RegisterRangedFloat3("Landscape.Water.Texture.SpecColour", m_refractionPixelCBCopy.m_specularRGB, TweakClass::AxisType_RGB, 0, 1);
    RegisterRangedFloat ("Landscape.Water.Texture.SpecPower", m_refractionPixelCBCopy.m_specularPower, 0, 1000.0f);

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

        sprintf_s(a, "Landscape.Water.Roughness.SpeedU[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars[i].z, -0.01f, 0.01f);

        sprintf_s(a, "Landscape.Water.Roughness.SpeedV[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars[i].w, -0.01f, 0.01f);
    }

    RegisterRangedFloat("Landscape.Water.SeaLevel", m_vertexCBCopy.m_seaLevel, 0.0f, 10.0f);
    RegisterRangedFloat("Landscape.Water.Refract.Scale", m_refractionPixelCBCopy.m_refractScale, 0, 30.0f);
    RegisterRangedFloat("Landscape.Water.Refract.DistScaleDiv", m_refractionPixelCBCopy.m_distScaleDiv, 0, 1.0f);

    RegisterRangedFloat("Landscape.Water.Reflect.Scale (used to scale additive reflection effect)", m_reflectionPixelCBCopy.m_reflectScale, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.Reflect.FresnelBias (base fresnel, to add)", m_reflectionPixelCBCopy.m_fresnelBias, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.Reflect.FresnelPower (power to raise fresnel effect too)", m_reflectionPixelCBCopy.m_fresnelPower, 0, 10.0f);
}

Water::~Water()
{
    delete m_vertexReflectionConstantBuffer;
    delete m_vertexConstantBuffer;
    delete m_reflectionPixelConstantBuffer;
    delete m_refractionPixelConstantBuffer;

    delete m_vertexShader;
    delete m_refractionPixelShader;
    delete m_reflectionPixelShader;

    delete m_vertexBuffer;
    delete m_indexBuffer;

    delete m_rasteriserState;
    delete m_reflectionBlendState;

    TextureManager::Free(m_waterTexture);
    TextureManager::Free(m_waterNormal);
    delete m_sampler;

    delete m_linearDepth;
    delete m_backgroundTexture;

    TextureManager::Free(m_roughnessTexture);
}

void Water::AddLightingDefines(ShaderCodeSetup& setup)
{
    setup.AddDefine("LIGHTING", "1");
    setup.AddDefine("AMBIENT_LIGHTING", "1");
    setup.AddDefine("DIFFUSE_LIGHTING", "1");
    setup.AddDefine("SPECULAR_LIGHTING", "1");
}

void Water::Update(const float dt)
{
    m_vertexCBCopy.m_time += dt;
}

void Water::Render(Device * device, const DirectX::XMMATRIX& matrix, Texture* target) const
{
    ScopedDebugEvent marker(device, "Water");

    // get ReflectionView data
    DirectX::XMMATRIX landscapeMatrix;
    Camera* camera;
    Texture* reflectionTexture;
    ReflectionView::Water_GetVars(landscapeMatrix, &camera, &reflectionTexture);

    // set reflection constant buffer (tbh this isn't really used globally at all :P)
    {
        ReflectionVertexCB* vcb = (ReflectionVertexCB*)device->Map(m_vertexReflectionConstantBuffer);
        vcb->m_reflectionMatrix = device->BuildWorldViewProjectionMatrix(landscapeMatrix, camera);
        device->Unmap(m_vertexReflectionConstantBuffer);
    }

    // prepare linear depth texture
    {
        ScopedDebugEvent marker(device, "LinearDepth");

        Texture* mrt[] = { m_linearDepth };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetPixelShaderResource(0, device->GetDepthStencilTexture(), m_sampler);
        device->RenderFullScreenShader(Device::FullScreenShader_LineariseDepth);
    }

    // copy: this is unfortunate, but does promote the use of blending for transparent passes (which is a good thing!)
    {
        ScopedDebugEvent marker(device, "CopyBackground");

        Texture* mrt[] = { m_backgroundTexture };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

        device->SetPixelShaderResource(0, target, m_sampler);
        device->RenderFullScreenShader(Device::FullScreenShader_Copy);
    }

    {
        // set targets
        device->ClearShaderResources(); // warning fix
        Texture* mrt[] = { target, device->GetDeferredNormalsTexture() };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), device->GetDepthStencilTexture());

        device->SetObjectRenderData(ObjectRenderData(matrix));

        // common vertex stuff
        {
            VertexCB* vcb = (VertexCB*)device->Map(m_vertexConstantBuffer);
            memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
            device->Unmap(m_vertexConstantBuffer);

            // tbh, if we're copying in the buffers each frame then having an extra CB is a bit pointless
            device->SetVertexConstantBuffer(Device::VertexConstantBufferID_Reflection, m_vertexReflectionConstantBuffer);
            device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);

            device->SetVertexShaderResource(0, m_roughnessTexture, m_sampler);
            device->SetVertexShaderResource(1, m_waterNormal, m_sampler); // move to landscape?

            device->SetVertexShader(m_vertexShader);
        }

        device->SetVertexBuffer(m_vertexBuffer);
        device->SetIndexBuffer(m_indexBuffer);
        device->SetTopology(DeviceTopology_TriStrip);

        //device->PushRasteriserState(m_rasteriserState);

        // refraction pass: simply overwrite pixels
        {
            ScopedDebugEvent marker(device, "Refraction");

            RefractionPixelCB* pcb = (RefractionPixelCB*)device->Map(m_refractionPixelConstantBuffer);
            memcpy(pcb, &m_refractionPixelCBCopy, sizeof(m_refractionPixelCBCopy));
            device->Unmap(m_refractionPixelConstantBuffer);

            device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_refractionPixelConstantBuffer);

            device->SetPixelShader(m_refractionPixelShader);

            device->SetPixelShaderResource(0, m_waterTexture, m_sampler);
            device->SetPixelShaderResource(1, m_backgroundTexture, m_sampler);
            device->SetPixelShaderResource(2, m_linearDepth, m_sampler);

            device->DrawIndexed((UINT)m_numIndices, 0, 0);
        }

        // reflection pass: additive blend
        {
            ScopedDebugEvent marker(device, "Reflection");

            device->PushBlendState(m_reflectionBlendState);

            RefractionPixelCB* pcb = (RefractionPixelCB*)device->Map(m_reflectionPixelConstantBuffer);
            memcpy(pcb, &m_reflectionPixelCBCopy, sizeof(m_reflectionPixelCBCopy));
            device->Unmap(m_reflectionPixelConstantBuffer);

            device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_reflectionPixelConstantBuffer);

            device->SetPixelShader(m_reflectionPixelShader);

            device->SetPixelShaderResource(0, reflectionTexture, m_sampler);

            device->DrawIndexed((UINT)m_numIndices, 0, 0);

            device->PopBlendState();
        }

        //device->PopRasteriserState();
    }

    //

    char a[64];
    sprintf_s(a, "time: %.02f", m_vertexCBCopy.m_time);
    Text::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}

void Water::RebuildAllShaders(Device* device)
{
    device->RecompileShaders(&m_vertexShader, &m_refractionPixelShader);
    device->RecompileShaders(&m_vertexShader, &m_reflectionPixelShader);
}

float Water::GetSeaLevel() const
{
    return m_vertexCBCopy.m_seaLevel;
}