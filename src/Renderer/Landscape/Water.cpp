#include "stdafx.h"
#include "Renderer/Landscape/Water.h"
#include "Renderer/Landscape/Terrain.h"
#include "Renderer/View/ReflectionView.h"
#include "Renderer/DebugUtil/DebugText.h"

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
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "System/FileSystem.h"

//#define BACKGROUND_PASS_AND_LINEARISE_DEPTH
#define WATER_PER_PIXEL_NORMAL

int WaterPass::m_subDiv = 256;

WaterPass::WaterPass(Device* device/*, const char* seaMask*/)
    : Pass("water")
{
    //
    // setup constant buffers
    //

    m_vertexCBCopy.m_seaLevel = 0.16f;
    m_vertexCBCopy.m_waterVars.m_amplitude = 10.0f;
    m_vertexCBCopy.m_waterVars.m_time = 0.0f;
    m_vertexCBCopy.m_tiling = 30.0f;
    m_vertexCBCopy.m_waterVars.m_roughnessBoost = 0.4f;
    m_vertexCBCopy.m_pixelSize.x = 1.0f / m_subDiv;
    m_vertexCBCopy.m_pixelSize.y = 1.0f / m_subDiv;
    m_vertexCBCopy.m_waterVars.m_waterNormalY = 1.0f;
    // tile
    m_vertexCBCopy.m_waterVars.m_waterLayer[0].m_tile = 3.0f + 0.65f;
    m_vertexCBCopy.m_waterVars.m_waterLayer[1].m_tile = 3.0f + 1.0f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars.m_waterLayer[2].m_tile = 0.05f;
    // ampl
    m_vertexCBCopy.m_waterVars.m_waterLayer[0].m_ampl = 0.19f;
    m_vertexCBCopy.m_waterVars.m_waterLayer[1].m_ampl = 0.1f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars.m_waterLayer[2].m_ampl = 0.2f;
    // speedu
    m_vertexCBCopy.m_waterVars.m_waterLayer[0].m_speedU = 0.01f;
    m_vertexCBCopy.m_waterVars.m_waterLayer[1].m_speedU = -0.01f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars.m_waterLayer[2].m_speedU = 0.01f;
    // speedv
    m_vertexCBCopy.m_waterVars.m_waterLayer[0].m_speedV = 0.01f;
    m_vertexCBCopy.m_waterVars.m_waterLayer[1].m_speedV = -0.01f;
    if (NumWaterLayer > 2)
        m_vertexCBCopy.m_waterVars.m_waterLayer[2].m_speedV = 0.01f;

    // pixel constant buffer
    //m_refractionPixelCBCopy.m_colourMul = DirectX::XMFLOAT3(0.21f, 0.38f, 0.71f); // better for a multiply
    //m_refractionPixelCBCopy.m_colourMul = DirectX::XMFLOAT3(0.00f, 0.05f, 0.08f); // better for a flat colour
    m_refractionPixelCBCopy.m_colourMul = DirectX::XMFLOAT3(0.00f, 0.1f, 0.16f); // better for a flat colour. brighter=less contrast on dark parts
    m_refractionPixelCBCopy.m_specularRGB = DirectX::XMFLOAT3(0.05f, 0.05f, 0.02f);
    m_refractionPixelCBCopy.m_specularPower = 1000.0f;
    m_refractionPixelCBCopy.m_inlandLumBoost = 0.7f;
    m_refractionPixelCBCopy.m_oneOverScreenSize = DirectX::XMFLOAT2(1.0f / device->GetWidth(), 1.0f / device->GetHeight()); // <<<<<<<<<<< TODO: needs updating
    m_refractionPixelCBCopy.m_refractScale = 20.0f;
    m_refractionPixelCBCopy.m_distScaleDiv = 0.35f;
    m_refractionPixelCBCopy.m_waterBlendBias = 0.4f;

    m_reflectionPixelCBCopy.m_reflectScale = 0.6f;
    m_reflectionPixelCBCopy.m_fresnelBias = /*0.35f;*/0.2f;
    m_reflectionPixelCBCopy.m_fresnelPower = 5.0f;
    m_reflectionPixelCBCopy.m_oneOverScreenSize = DirectX::XMFLOAT2(1.0f / device->GetWidth(), 1.0f / device->GetHeight()); // <<<<<<<<<<< TODO: needs updating

    // setup UniformData we'll reference in GatherSubPassSetups()
    m_VertUB.Init("cbData", &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    m_refractionFragUB.Init("cbData", &m_refractionPixelCBCopy, sizeof(m_refractionPixelCBCopy));
    m_reflectionFragUB.Init("cbData", &m_reflectionPixelCBCopy, sizeof(m_reflectionPixelCBCopy));

    //
    // geometry
    //

    // HACK: create ShaderCode needed for VertexLayout
    ShaderDefineVector waterVertexDefines;
    waterVertexDefines.push_back(ShaderDefine("VERTEX_SHADER", "1"));
    ShaderCodeSetup vertexSetup(ShaderType_Vert, "WaterVertex.hlsl", &waterVertexDefines, true);
    std::shared_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));

    // HACK: create a stub layout so we have something to create a vertex buffer from
    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::shared_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Vertex));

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
    // tweakables
    //

    RegisterRangedFloat("Landscape.Water.Texture.SeaTexTiling", m_vertexCBCopy.m_tiling, 0.0f, 10.0f);
    RegisterRangedFloat3("Landscape.Water.Texture.ColourMul", m_refractionPixelCBCopy.m_colourMul, TweakClass::AxisType_RGB, 0, 1);
    RegisterRangedFloat3("Landscape.Water.Texture.SpecColour", m_refractionPixelCBCopy.m_specularRGB, TweakClass::AxisType_RGB, 0, 1);
    RegisterRangedFloat("Landscape.Water.Texture.SpecPower", m_refractionPixelCBCopy.m_specularPower, 0, 1000.0f);

    RegisterRangedFloat("Landscape.Water.Roughness.Amplitude", m_vertexCBCopy.m_waterVars.m_amplitude, 0.0f, 40.0f);
    RegisterRangedFloat("Landscape.Water.Roughness.RoughBoost", m_vertexCBCopy.m_waterVars.m_roughnessBoost, 0.0f, 1.0f);
    RegisterRangedFloat("Landscape.Water.Roughness.WaterNormalY", m_vertexCBCopy.m_waterVars.m_waterNormalY, 0.0f, 2.0f);
    for (int i = 0; i < NumWaterLayer; ++i)
    {
        char a[256];

        sprintf_s(a, "Landscape.Water.Roughness.Tile[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_tile, 0.0f, 1.0f);

        sprintf_s(a, "Landscape.Water.Roughness.Ampl[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_ampl, 0.0f, 1.0f);

        sprintf_s(a, "Landscape.Water.Roughness.SpeedU[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_speedU, -0.01f, 0.01f);

        sprintf_s(a, "Landscape.Water.Roughness.SpeedV[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_speedV, -0.01f, 0.01f);
    }

    RegisterRangedFloat("Landscape.Water.SeaLevel", m_vertexCBCopy.m_seaLevel, 0.0f, 10.0f);
    RegisterRangedFloat("Landscape.Water.Refract.Scale", m_refractionPixelCBCopy.m_refractScale, 0, 30.0f);
    RegisterRangedFloat("Landscape.Water.Refract.DistScaleDiv", m_refractionPixelCBCopy.m_distScaleDiv, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.Refract.WaterBlendBias", m_refractionPixelCBCopy.m_waterBlendBias, 0, 1.0f);

    RegisterRangedFloat("Landscape.Water.Reflect.Scale (used to scale additive reflection effect)", m_reflectionPixelCBCopy.m_reflectScale, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.Reflect.FresnelBias (base fresnel, to add)", m_reflectionPixelCBCopy.m_fresnelBias, 0, 1.0f);
    RegisterRangedFloat("Landscape.Water.Reflect.FresnelPower (power to raise fresnel effect too)", m_reflectionPixelCBCopy.m_fresnelPower, 0, 10.0f);
}

void WaterPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    const char* refractTarget = "refractTarget";
    const char* linearDepthTarget = "linearDepth";

    struct
    {
        const char* samplerName;
        const char* fileName;
    } waterVertTextures[] =
    {
        { "g_roughnessTexture", "terrain/seamask-blur.tga" },
        { "g_waterTexture",     "terrain/water 0340normal.png" },
    };
    const char* waterSurfaceTexture = "terrain/seamless-water-texture-animation-design-ideas-1.png";

    // duplicate source (so we have non-water geometry as a background)
    {
        SubPassSetup setup(templateData, "refract-fill-bg-copy");
        setup.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        setup.AddColourOutput(refractTarget);
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        subPassSetups.push_back(setup);
    }

    // duplicate depth buffer (we'll need to sample it and use it for depth testing)
    {
        SubPassSetup setup(templateData, "refract-depth-copy");
        setup.AddFragColourPassInput("g_depthTexture", SubPassSetup::AttachmentNameDepth); // technically not a colour input
        setup.AddColourOutput(linearDepthTarget, BlendMode_None, DeviceRenderTargetFormat_R_Float);
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("LineariseDepthPixel.hlsl");
        subPassSetups.push_back(setup);
    }

#ifdef WATER_PER_PIXEL_NORMAL
    const char* waterFragDefines = "PIXEL_SHADER,WATER_PER_PIXEL_NORMAL";
#else
    const char* waterFragDefines = "PIXEL_SHADER";
#endif

    // refraction: render water geometry, using a shader which will refract the original source
    {
        SubPassSetup setup(templateData, "refract-water");
        for (size_t i = 0; i < ARRAY_SIZE(waterVertTextures); ++i)
        {
            setup.AddVertFileInput(waterVertTextures[i].samplerName, waterVertTextures[i].fileName, true);
            setup.AddFragFileInput(waterVertTextures[i].samplerName, waterVertTextures[i].fileName, true);
        }
        setup.AddFragColourPassInput("g_backgroundTexture", SubPassSetup::AttachmentNameSource);
        setup.AddFragColourPassInput("g_depthTexture", linearDepthTarget);
        setup.AddFragFileInput("g_waterColourTexture", waterSurfaceTexture);
        setup.AddColourOutput(refractTarget);
        setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth);
        setup.SetVertShader(ShaderData("WaterVertex.hlsl", &m_VertUB, "VERTEX_SHADER"));
        setup.SetFragShader(ShaderData("WaterRefractionPixel.hlsl", &m_refractionFragUB, waterFragDefines));
        setup.SetRenderCallback(PassID_Refraction);
        setup.SetOutputLoadOp(LoadOp_Load);
        subPassSetups.push_back(setup);
    }

    // reflection: draw water geometry with reflection shader, 
    // this will blend the refracted result of previous pass with reflection (from sampling reflected view)
    {
        SubPassSetup setup(templateData, "reflect-water");
        for (size_t i = 0; i < ARRAY_SIZE(waterVertTextures); ++i)
        {
            setup.AddVertFileInput(waterVertTextures[i].samplerName, waterVertTextures[i].fileName, true);
            setup.AddFragFileInput(waterVertTextures[i].samplerName, waterVertTextures[i].fileName, true);
        }
        setup.AddFragColourPassInput("g_reflectionTexture", "reflectionScene");
        setup.AddColourOutput(refractTarget, BlendMode_Alpha);
        setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth); // need for depth test
        setup.SetVertShader(ShaderData("WaterVertex.hlsl", &m_VertUB, "VERTEX_SHADER"));
        setup.SetFragShader(ShaderData("WaterReflectionPixel.hlsl", &m_reflectionFragUB, waterFragDefines));
        setup.SetRenderCallback(PassID_Reflection);
        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
}

void WaterPass::Render(Device* device, const RenderData& renderData)
{
    switch (renderData.m_callbackID)
    {
    case PassID_Refraction:
        RenderRefraction(device);
        break;

    case PassID_Reflection:
        RenderReflection(device);
        break;
    }
}

#if 0
void foo()
{
#ifdef BACKGROUND_PASS_AND_LINEARISE_DEPTH
    m_backgroundTexture = device->CreateRenderTarget(ResourceName("LinearDepth"), device->GetWidth(), device->GetHeight(), (DeviceRenderTargetFormat)ReflectionView::RenderTargetFormat);

    // probably this could be lower resolution
    m_linearDepth = device->CreateRenderTarget(ResourceName("LinearDepth"), device->GetWidth(), device->GetHeight(), DeviceRenderTargetFormat_R_Float);
#else
#endif

    // textures

    MaterialTextureSetup roughnessTextureSetup(0);
    roughnessTextureSetup.Init(seaMask);
    roughnessTextureSetup.m_forceLinear = true;
    //m_roughnessTexture = TextureManager::Load(roughnessTextureSetup);

    MaterialTextureSetup waterTextureSetup(0);
    waterTextureSetup.Init("seamless-water-texture-animation-design-ideas-1.dds");
    //m_waterTexture = TextureManager::Load(waterTextureSetup);

    MaterialTextureSetup waterNormalTextureSetup(1);
    int waterLoadResult;
    waterNormalTextureSetup.Init("water 0340normal.dds"); // nb. had to texconv to png, *then* dds, or i got strange results
    waterNormalTextureSetup.m_forceLinear = true;
    //m_waterNormal = TextureManager::Load(waterNormalTextureSetup, &waterLoadResult);

    // samplers <<< idk if i have to come back to this
    //TextureSamplerSetup samplerSetup;
    //m_sampler = device->CreateTextureSampler(samplerSetup, m_waterTexture->GetMipLevels());

    // states
    //RasteriserStateSetup setup;
    //setup.m_cullMode = CullMode_Back;
    //setup.m_wireframe = true;
    //m_rasteriserState = device->CreateRasteriserState(ResourceName("waterWireframeRS"), setup);

    //BlendStateSetup reflectBsSetup;
    //reflectBsSetup.AdditiveBlend = true;
    //m_reflectionBlendState = device->CreateBlendState(ResourceName("WaterReflectBS"), reflectBsSetup);

    // shaders
    ShaderCodeSetup vertexSetup(ShaderType_Vert, "WaterVertex.hlsl", nullptr, true);
    ShaderCodeSetup refractionPixelSetup(ShaderType_Frag, "WaterRefractionPixel.hlsl", nullptr, true);
    ShaderCodeSetup reflectionPixelSetup(ShaderType_Frag, "WaterReflectionPixel.hlsl", nullptr, true);

    AddLightingDefines(refractionPixelSetup);
    AddLightingDefines(reflectionPixelSetup);

//TODO: needs fixing (code has moved)
//    if (waterLoadResult & Device::LoadResult_IsX2Bias)
//        vertexSetup.AddDefine("NORMAL_TEXTURE_ALREADY_X2BIASED", "1");

    std::shared_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));
    std::shared_ptr<ShaderCode> refractionPixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(refractionPixelSetup));
    std::shared_ptr<ShaderCode> reflectionPixelShaderCode = std::unique_ptr<ShaderCode>(device->Compile(reflectionPixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::shared_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(Vertex));

#if 0
    m_vertexShader = device->CreateVertexShader(vertexShaderCode.get());
    m_refractionPixelShader = device->CreatePixelShader(refractionPixelShaderCode.get());
    m_reflectionPixelShader = device->CreatePixelShader(reflectionPixelShaderCode.get());
#else
    PipelineStateSetup refractionPipelineStateSetup(
        vertexShaderCode,
        refractionPixelShaderCode,
        layout,
        DeviceTopology_TriStrip);

    m_refractionPipeline = device->CreatePipelineState(ResourceName("WaterRefraction"), refractionPipelineStateSetup);

    PipelineStateSetup reflectionPipelineStateSetup(
        vertexShaderCode,
        reflectionPixelShaderCode,
        layout,
        DeviceTopology_TriStrip);
    reflectionPipelineStateSetup.m_blend.AdditiveBlend = true;

    m_reflectionPipeline = device->CreatePipelineState(ResourceName("WaterReflection"), reflectionPipelineStateSetup);
#endif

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
    //m_vertexReflectionConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterReflVCB"), NULL, sizeof(ReflectionVertexCB), true);

    // vertex constant buffer
    //m_vertexConstantBuffer = device->CreateConstantBuffer(ResourceName("WaterVCB"), NULL, sizeof(VertexCB), true);


    // materials
    FileSystem::PushCWD("terrain");

    MaterialSetup refractionMaterialSetup;
    refractionMaterialSetup.SetTexture(ShaderType_Vert, roughnessTextureSetup);
    refractionMaterialSetup.SetTexture(ShaderType_Vert, waterNormalTextureSetup);
    refractionMaterialSetup.AddConstantBuffer(Device::VertexConstantBufferID_PostProcess, ShaderType_Vert, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    // TODO: Device::VertexConstantBufferID_Reflection, m_vertexReflectionConstantBuffer
    // TODO: Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer
    refractionMaterialSetup.SetTexture(ShaderType_Frag, waterTextureSetup);
    // TODO: m_backgroundTexture
    // TODO: m_linearDepth
    refractionMaterialSetup.AddConstantBuffer(Device::VertexConstantBufferID_PostProcess, ShaderType_Frag, &m_refractionPixelCBCopy, sizeof(m_refractionPixelCBCopy));
    m_refractionMaterial = MaterialManager::Alloc(refractionMaterialSetup);

    MaterialSetup reflectionMaterialSetup;
    reflectionMaterialSetup.SetTexture(ShaderType_Vert, roughnessTextureSetup);
    reflectionMaterialSetup.SetTexture(ShaderType_Vert, waterNormalTextureSetup);
    reflectionMaterialSetup.AddConstantBuffer(Device::VertexConstantBufferID_PostProcess, ShaderType_Vert, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    // TODO: Device::VertexConstantBufferID_Reflection, m_vertexReflectionConstantBuffer
    // TODO: Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer
//    reflectionMaterialSetup.SetTexture(ShaderType_Frag, reflectionTexture); // TODO: get this from ReflectionView::Water_GetVars() somehow
    reflectionMaterialSetup.AddConstantBuffer(Device::VertexConstantBufferID_PostProcess, ShaderType_Frag, &m_reflectionPixelCBCopy, sizeof(m_reflectionPixelCBCopy));
    m_reflectionMaterial = MaterialManager::Alloc(reflectionMaterialSetup);

    FileSystem::PopCWD();

}
#endif

WaterPass::~WaterPass()
{
    //delete m_vertexReflectionConstantBuffer;
    //delete m_vertexConstantBuffer;
    //delete m_reflectionPixelConstantBuffer;
    //delete m_refractionPixelConstantBuffer;

    //delete m_vertexShader;
    //delete m_refractionPixelShader;
    //delete m_reflectionPixelShader;

    delete m_vertexBuffer;
    delete m_indexBuffer;

    //delete m_rasteriserState;
    //delete m_reflectionBlendState;

    //TextureManager::Free(m_waterTexture);
    //TextureManager::Free(m_waterNormal);
    //delete m_sampler;

#ifdef BACKGROUND_PASS_AND_LINEARISE_DEPTH
    delete m_linearDepth;
    delete m_backgroundTexture;
#else
#endif

    //TextureManager::Free(m_roughnessTexture);
}

void WaterPass::AddLightingDefines(ShaderCodeSetup& setup)
{
    setup.AddDefine("LIGHTING", "1");
    setup.AddDefine("AMBIENT_LIGHTING", "1");
    setup.AddDefine("DIFFUSE_LIGHTING", "1");
    setup.AddDefine("SPECULAR_LIGHTING", "1");
}

void WaterPass::LandscapeUpdate(Device* device, const float dt, const DirectX::XMMATRIX& landscapeMatrix)
{
    m_vertexCBCopy.m_waterVars.m_time += dt;
    m_landscapeMatrix = landscapeMatrix;

    // - update the vcb & set PostProcess::UniformBufferData::m_dirty
    // - so when we call PassChain::UpdateUniformBuffers() -> SubPass::UpdateUniformBuffers(), it is read and
    //   it will then MapUniformBuffer() the Material, copying the data to the Material's UniformBufferSlot::m_hostCurrData
    //   and set UniformBufferSlot::m_dirty
    // - finally, when we Device::SetMaterial(), the UniformBufferSlot::m_dirty flag is checked
    //   and we copy from UniformBufferSlot::m_hostCurrData to the live uniform buffer
    ReflectionView::Water_GetReflectionMatrix(device, m_vertexCBCopy.m_reflectionMatrix);

    WaterNormalFragment frag;
    frag.m_modelMatrix = landscapeMatrix;
    frag.m_waterVars = m_vertexCBCopy.m_waterVars;
    m_refractionPixelCBCopy.m_waterNormalFragment = frag;
    m_reflectionPixelCBCopy.m_waterNormalFragment = frag;

    m_VertUB.m_dirty = true;
    m_refractionFragUB.m_dirty = true;
    m_reflectionFragUB.m_dirty = true;
}

//void Water::Render(Device * device, const DirectX::XMMATRIX& matrix, Texture* target) const
void WaterPass::RenderRefraction(Device* device) const
{
    ScopedDebugEvent marker(device, "Water");

#if 0
    // TODO: TECHNICALLY THIS SHOULD BE IN THE REFLECTION BLOCK, I'M TRYING TO MINIMISE DIFFS
    // >>

    // get ReflectionView data
    DirectX::XMMATRIX landscapeMatrix;
    Camera* camera;
    Texture* reflectionTexture;
    ReflectionView::Water_GetVars(landscapeMatrix, &camera, &reflectionTexture);

    // set reflection constant buffer
    // note: although the matrix is used in both vertex shaders, it's only used in the fragment shader of reflection
    {
        VertexCB* vcb = (VertexCB*)device->MapUniformBuffer(m_reflectionMaterial, ShaderType_Vert, 0);
        memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
        vcb->m_reflectionMatrix = device->BuildWorldViewProjectionMatrix(landscapeMatrix, camera);
        device->UnmapUniformBuffer(m_reflectionMaterial, ShaderType_Vert, 0);
    }

    // <<
#endif

#ifdef BACKGROUND_PASS_AND_LINEARISE_DEPTH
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
#endif

    {
#ifdef BACKGROUND_PASS_AND_LINEARISE_DEPTH
        // set targets
        device->ClearShaderResources(); // warning fix
        Texture* mrt[] = { target, device->GetDeferredNormalsTexture() };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), device->GetDepthStencilTexture());
#else
        // now we've stripped the previous passes, we're rendering to the default target anyway
#endif

        device->SetObjectRenderData(ObjectRenderData(m_landscapeMatrix));

        /* common vertex stuff
        {
            VertexCB* vcb = (VertexCB*)device->MapUniformBuffer(m_vertexConstantBuffer);
            memcpy(vcb, &m_vertexCBCopy, sizeof(m_vertexCBCopy));
            device->UnmapUniformBuffer(m_vertexConstantBuffer);

            // tbh, if we're copying in the buffers each frame then having an extra CB is a bit pointless
            device->SetVertexConstantBuffer(Device::VertexConstantBufferID_Reflection, m_vertexReflectionConstantBuffer);
            device->SetVertexConstantBuffer(Device::VertexConstantBufferID_PostProcess, m_vertexConstantBuffer);

            device->SetVertexShaderResource(0, m_roughnessTexture, m_sampler);
            device->SetVertexShaderResource(1, m_waterNormal, m_sampler); // move to landscape?

            device->SetVertexShader(m_vertexShader);
        }*/

        //device->SetVertexBuffer(m_vertexBuffer);
        //device->SetIndexBuffer(m_indexBuffer);
        //device->SetTopology(DeviceTopology_TriStrip);

        //device->PushRasteriserState(m_rasteriserState);

        // refraction pass: simply overwrite pixels
        {
            ScopedDebugEvent marker(device, "Refraction");

#if 0
            RefractionPixelCB* pcb = (RefractionPixelCB*)device->MapUniformBuffer(/*m_refractionPixelConstantBuffer*/m_refractionMaterial, ShaderType_Frag, 0);
            memcpy(pcb, &m_refractionPixelCBCopy, sizeof(m_refractionPixelCBCopy));
            device->UnmapUniformBuffer(/*m_refractionPixelConstantBuffer*/m_refractionMaterial, ShaderType_Frag, 0);

            /*device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_refractionPixelConstantBuffer);

            device->SetPixelShader(m_refractionPixelShader);

            device->SetPixelShaderResource(0, m_waterTexture, m_sampler);
            device->SetPixelShaderResource(1, m_backgroundTexture, m_sampler);
            device->SetPixelShaderResource(2, m_linearDepth, m_sampler);*/
            device->SetPipelineState(m_refractionPipeline);
            device->SetVertexBuffer(m_vertexBuffer);
            device->SetIndexBuffer(m_indexBuffer);
            device->SetMaterial(m_refractionMaterial);
#else
            device->SetVertexBuffer(m_vertexBuffer);
            device->SetIndexBuffer(m_indexBuffer);
#endif

            device->DrawIndexed((UINT)m_numIndices, 0, 0);
        }
    }
}

void WaterPass::RenderReflection(Device* device) const
{
    device->SetObjectRenderData(ObjectRenderData(m_landscapeMatrix));

    {
        // reflection pass: additive blend
        {
            ScopedDebugEvent marker(device, "Reflection");

            /*device->PushBlendState(m_reflectionBlendState);*/

#if 0
            RefractionPixelCB* pcb = (RefractionPixelCB*)device->MapUniformBuffer(/*m_reflectionPixelConstantBuffer*/m_reflectionMaterial, ShaderType_Frag, 0);
            memcpy(pcb, &m_reflectionPixelCBCopy, sizeof(m_reflectionPixelCBCopy));
            device->UnmapUniformBuffer(/*m_reflectionPixelConstantBuffer*/m_reflectionMaterial, ShaderType_Frag, 0);

            /*device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_reflectionPixelConstantBuffer);

            device->SetPixelShader(m_reflectionPixelShader);

            device->SetPixelShaderResource(0, reflectionTexture, m_sampler);*/
            device->SetPipelineState(m_reflectionPipeline);
            device->SetVertexBuffer(m_vertexBuffer);
            device->SetIndexBuffer(m_indexBuffer);
            device->SetMaterial(m_reflectionMaterial);
#else
            device->SetVertexBuffer(m_vertexBuffer);
            device->SetIndexBuffer(m_indexBuffer);
#endif

            device->DrawIndexed((UINT)m_numIndices, 0, 0);

            /*device->PopBlendState();*/
        }

        //device->PopRasteriserState();
    }

    //

    char a[64];
    sprintf_s(a, "time: %.02f", m_vertexCBCopy.m_waterVars.m_time);
    DebugText::Render2D(a, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}

//void WaterPass::RebuildAllShaders(Device* device)
//{
//    device->RecompileShaders(&m_vertexShader, &m_refractionPixelShader);
//    device->RecompileShaders(&m_vertexShader, &m_reflectionPixelShader);
//}

float WaterPass::GetSeaLevel() const
{
    return m_vertexCBCopy.m_seaLevel;
}