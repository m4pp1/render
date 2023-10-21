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
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/Buffer/IndexBuffer.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Material/MaterialSetup.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "System/ConfigFile.h"
#include "System/FileSystem.h"

//#define BACKGROUND_PASS_AND_LINEARISE_DEPTH // TODO: this is very legacy and should probably be binned
#define WATER_PER_PIXEL_NORMAL
#define WATER_USE_NORMAL_MAP_ARRAY

// - use a downscaled copy of the original image as input
//   rather than (full resolution) copying the original then using depth test to only draw the water over the top.
// - i always resented doing this as it reduces the quality of what you see beneath the water, 
//   but it does save fill rate, which is becoming quite a problem on mobile
// - could become an option instead of a define (or a platform ifdef)
// - doesn't help a lot on android (tiled rendering?) but worth keeping as a backup
#define WATER_USE_LOWRES_SOURCE

// unnecessary
//#define WATER_LINEARISE_DEPTH_PASS

int WaterGraphNode::m_subDiv = 256;

WaterGraphNode::WaterGraphNode(Device* device, const ConfigFile& config/*, const char* seaMask*/, const bool hasReflectPass, const bool halfResolution)
    : GraphNode("water")
    , m_hasReflectPass(hasReflectPass)
    , m_halfResolutionTarget(halfResolution)
    , m_halfResolutionDepthBuffer(halfResolution)
{
#ifdef WATER_USE_LOWRES_SOURCE
    m_halfResolutionTarget = true;
#endif

    //
    // setup builderConfig, for attach time
    //

    const ConfigFile::Section* waterSection = config.GetSection("water");
    m_builderConfig.m_roughnessMask = waterSection->GetValue("roughnessMask");
    m_builderConfig.m_surface = waterSection->GetValue("surface");
    if (const char* normalMaps = waterSection->GetValue("normalMaps"))
    {
        std::string normalMapsNonConst(normalMaps);
        const char* delimit = ",";

        for (char* token = strtok(const_cast<char*>(normalMapsNonConst.c_str()), delimit); token; token = strtok(nullptr, delimit))
            m_builderConfig.m_normalMaps.push_back(token);
    }
    assert(m_builderConfig.m_normalMaps.size() == 2);
    m_builderConfig.m_normalMap = waterSection->GetValue("normalMap");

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
    //m_refractionPixelCBCopy.m_colourMul = glm::vec3(0.21f, 0.38f, 0.71f); // better for a multiply
    //m_refractionPixelCBCopy.m_colourMul = glm::vec3(0.00f, 0.05f, 0.08f); // better for a flat colour
    m_refractionPixelCBCopy.m_colourMul = glm::vec3(0.00f, 0.1f, 0.16f); // better for a flat colour. brighter=less contrast on dark parts
    m_refractionPixelCBCopy.m_specularRGB = glm::vec3(0.05f, 0.05f, 0.02f);
    m_refractionPixelCBCopy.m_specularPower = 1000.0f;
    m_refractionPixelCBCopy.m_inlandLumBoost = 0.7f;
    m_refractionPixelCBCopy.m_refractScale = 20.0f;
    m_refractionPixelCBCopy.m_distScaleDiv = 0.35f;
    m_refractionPixelCBCopy.m_waterBlendBias = 0.4f;

    m_reflectionPixelCBCopy.m_reflectScale = 0.6f;
    m_reflectionPixelCBCopy.m_fresnelBias = /*0.35f;*/0.2f;
    m_reflectionPixelCBCopy.m_fresnelPower = 5.0f;

    UpdateScreenSize(device);

    // setup UniformData we'll reference in GatherPassSetups()
    m_VertUB.Init("cbData", &m_vertexCBCopy, sizeof(m_vertexCBCopy));
    m_refractionFragUB.Init("cbData", &m_refractionPixelCBCopy, sizeof(m_refractionPixelCBCopy));
    m_reflectionFragUB.Init("cbData", &m_reflectionPixelCBCopy, sizeof(m_reflectionPixelCBCopy));

    //
    // geometry
    //

    // HACK: create ShaderCode needed for VertexLayout
    ShaderDefineVector waterVertexDefines;
    waterVertexDefines.push_back(ShaderDefine("VERTEX_SHADER", "1"));
#ifdef WATER_USE_NORMAL_MAP_ARRAY
    waterVertexDefines.push_back(ShaderDefine("WATER_USE_NORMAL_MAP_ARRAY", "1"));
#endif
    ShaderCodeSetup vertexSetup(ShaderType_Vert, "WaterVertex.hlsl", &waterVertexDefines, true);
    std::shared_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertexSetup));

    // HACK: create a stub layout so we have something to create a vertex buffer from
    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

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

            v->m_pos = glm::vec3(xf, 0.0f, zf);

            v->m_uv = glm::vec2(uf, 1.0f - vf);

            v++;
        }
    }

    m_vertexBuffer = device->CreateVertexBuffer(ResourceName("WaterVB"), vertices, (uint)layoutSetup.GetStructSize(), (uint)numVertices, layoutSetup, true);
    m_numVertices = numVertices;

    delete[] vertices;

    // index buffer
    size_t numIndices = ((m_subDiv + 1) * 2 + 2) * (m_subDiv);
    u32* indices = new u32[numIndices];
    u32* iptr = indices;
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

    m_indexBuffer = device->CreateIndexBuffer(ResourceName("WaterIB"), indices, (uint)numIndices);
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

        sprintf(a, "Landscape.Water.Roughness.Tile[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_tile, 0.0f, 1.0f);

        sprintf(a, "Landscape.Water.Roughness.Ampl[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_ampl, 0.0f, 1.0f);

        sprintf(a, "Landscape.Water.Roughness.SpeedU[%d]", i);
        RegisterRangedFloat(a, m_vertexCBCopy.m_waterVars.m_waterLayer[i].m_speedU, -0.01f, 0.01f);

        sprintf(a, "Landscape.Water.Roughness.SpeedV[%d]", i);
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

struct WaterTextures
{
    // TODO: this should be moved to reading from the config file, but since this is called at Attach time, we should save the data in a struct
    WaterTextures(GraphBuilder2::Builder& builder, WaterGraphNode::BuilderConfig& builderConfig)
    {
        hWaterSurface = builder.CreateFileInput(builderConfig.m_surface.c_str());
        hRoughness = builder.CreateFileInput(builderConfig.m_roughnessMask.c_str()); // remember to specify forceLinear when using later!

        std::vector<const char*> normalMaps;
        #ifdef WATER_USE_NORMAL_MAP_ARRAY
        for (const std::string& file : builderConfig.m_normalMaps)
            normalMaps.push_back(file.c_str());
        normalMapDefines = ",WATER_USE_NORMAL_MAP_ARRAY";
        #else
        normalMaps.push_back(builderConfig.m_normalMap.c_str());
        normalMapDefines = "";
        #endif

        hNormalMaps = builder.CreateFileArrayInput(normalMaps.data(), normalMaps.size()); // remember to specify forceLinear when using later!
    }

    void ApplyTo(GraphBuilder2::PassSetup& setup)
    {
        // vertex (TODO: would be nice if we could specify bitmasks, though obvs ShaderType_Vert is 0 currently)
        GraphBuilder2::InputRef roughnessInput("g_roughnessTexture", hRoughness,  ShaderType_Vert);
        GraphBuilder2::InputRef normalMapInput("g_waterTexture",     hNormalMaps, ShaderType_Vert);
        roughnessInput.m_forceLinear = true;
        normalMapInput.m_forceLinear = true;

        setup.AddInput(roughnessInput);
        setup.AddInput(normalMapInput);

        // fragment
        roughnessInput.m_shaderType = ShaderType_Frag;
        normalMapInput.m_shaderType = ShaderType_Frag;
        setup.AddInput(roughnessInput);
        setup.AddInput(normalMapInput);
    }

    GraphBuilder2::ResourceHandle hWaterSurface;
    GraphBuilder2::ResourceHandle hRoughness;

    GraphBuilder2::ResourceHandle hNormalMaps;
    const char* normalMapDefines;
};

void WaterGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hDepth = builderParams.GetDepth();

    #ifdef WATER_USE_LOWRES_SOURCE
    // copy "source" to downscaled "downscaleTarget". then render the water geometry (using the reduced  "downscaleTarget" texture) over the original "source" (which is kinda dubious)
    GraphBuilder2::Scale outputScale = GraphBuilder2::Scale::FromDivisor(2); // in the previous code this checked 'm_halfResolutionTarget' which was only set if 

    GraphBuilder2::ResourceHandle hDownscaledSourceCopy = builder.CreateColourOutput("downscaleTarget", 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &outputScale);
    GraphBuilder2::ResourceHandle hCopyOut = hDownscaledSourceCopy;
    GraphBuilder2::ResourceHandle hWaterRefractionIn = hDownscaledSourceCopy;
    GraphBuilder2::ResourceHandle hWaterRefractionOut = hSource;
    const char* copyPassName = "bg-downscale";
    #else
    // copy "source" to fullsize   "refractTarget".   then render the water geometry (using the fullsize "source"          texture) over the our new "refractTarget"
    GraphBuilder2::ResourceHandle hRefractTarget = builder.CreateColourOutput("refractTarget", 1, 1, DeviceRenderTargetFormat_DefaultColourTarget);
    GraphBuilder2::ResourceHandle hCopyOut = hRefractTarget;
    GraphBuilder2::ResourceHandle hWaterRefractionIn = hSource;
    GraphBuilder2::ResourceHandle hWaterRefractionOut = hRefractTarget;
    const char* copyPassName = "refract-fill-bg-copy";
    #endif

    #ifdef WATER_LINEARISE_DEPTH_PASS
    // linearise the depth to a new target (tbh only useful for debugging)
    GraphBuilder2::ResourceHandle hLinearDepth = builder.CreateColourOutput("linearDepth", 1, 1, DeviceRenderTargetFormat_R_Float);
    GraphBuilder2::ResourceHandle hWaterDepthInput = hLinearDepth;
    GraphBuilder2::Aspect refractionWaterDepthAspect = GraphBuilder2::Aspect::Colour;
    const char* depthDefines = "";
    #else
    // linearise the depth while we're doing the refraction
    GraphBuilder2::ResourceHandle hWaterDepthInput = hDepth;
    const char* depthDefines = ",LINEARISE_DEPTH";
    GraphBuilder2::Aspect refractionWaterDepthAspect = GraphBuilder2::Aspect::Depth;
    #endif

    WaterTextures waterTextures(builder, m_builderConfig);

    // duplicate source (so we have non-water geometry as a background)
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(hCopyOut, LoadOp::DontCare));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        builder.AddPass(copyPassName, setup);
    }

    #ifdef WATER_LINEARISE_DEPTH_PASS
    // duplicate depth buffer (we'll need to sample it and use it for depth testing)
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_depthTexture", hDepth, ShaderType_Frag, GraphBuilder2::Aspect::Depth));
        setup.AddOutput(GraphBuilder2::OutputRef(hLinearDepth, LoadOp::DontCare));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("LineariseDepthPixel.hlsl");

        builder.AddPass("refract-depth-copy", setup);
    }
    #endif

    char waterVertDefines[512], waterFragDefines[512];
    sprintf(waterVertDefines, "VERTEX_SHADER%s",  waterTextures.normalMapDefines);
    sprintf(waterFragDefines, "PIXEL_SHADER%s%s", waterTextures.normalMapDefines, depthDefines);
    #ifdef WATER_PER_PIXEL_NORMAL
    strcat(waterFragDefines, ",WATER_PER_PIXEL_NORMAL");
    #endif

    // refraction: render water geometry with *refraction* shader (distorts the original source)
    {
        GraphBuilder2::PassSetup setup;
        waterTextures.ApplyTo(setup);

        setup.AddInput(GraphBuilder2::InputRef("g_backgroundTexture",  hWaterRefractionIn,          ShaderType_Frag));
        setup.AddInput(GraphBuilder2::InputRef("g_depthTexture",       hWaterDepthInput,            ShaderType_Frag, refractionWaterDepthAspect));
        setup.AddInput(GraphBuilder2::InputRef("g_waterColourTexture", waterTextures.hWaterSurface, ShaderType_Frag)); // see #watersurfacebug in shader

        setup.AddOutput(GraphBuilder2::OutputRef(hWaterRefractionOut, LoadOp::Load));
        setup.AddOutput(GraphBuilder2::OutputRef(hDepth, LoadOp::Load)); // need for depth test

        setup.SetVertShader(GraphBuilder2::ShaderData("WaterVertex.hlsl",          &m_VertUB,           waterVertDefines));
        setup.SetFragShader(GraphBuilder2::ShaderData("WaterRefractionPixel.hlsl", &m_refractionFragUB, waterFragDefines));
        setup.m_depthStencil.m_depthWrite = false;
        setup.m_callbackID = PassID_Refraction;

        if (!m_hasReflectPass)
            setup.m_isResult = true;

        builder.AddPass("refract-water", setup);
    }

    // reflection: render water geometry with reflection shader (with alpha blend, bringing in results from the reflection scene render)
    if (m_hasReflectPass)
    {
        GraphBuilder2::PassSetup setup;
        waterTextures.ApplyTo(setup);

        GraphBuilder2::ResourceHandle hReflectionInput = builderParams.GetSceneAlias(GraphBuilder2::Scene::Reflection, GraphBuilder2::SceneOutput::Final);
        setup.AddInput(GraphBuilder2::InputRef("g_reflectionTexture", hReflectionInput, ShaderType_Frag));

        setup.AddOutput(GraphBuilder2::OutputRef(hWaterRefractionOut, LoadOp::Load, BlendMode_Alpha));
        setup.AddOutput(GraphBuilder2::OutputRef(hDepth, LoadOp::Load)); // need for depth test

        setup.SetVertShader(GraphBuilder2::ShaderData("WaterVertex.hlsl",          &m_VertUB,           waterVertDefines));
        setup.SetFragShader(GraphBuilder2::ShaderData("WaterReflectionPixel.hlsl", &m_reflectionFragUB, waterFragDefines));
        setup.m_callbackID = PassID_Reflection;
        setup.m_isResult = true;

        builder.AddPass("reflect-water", setup);
    }
}

void WaterGraphNode::RenderSubPass(Device* device, const RenderData& renderData)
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

WaterGraphNode::~WaterGraphNode()
{
    delete m_vertexBuffer;
    delete m_indexBuffer;

#ifdef BACKGROUND_PASS_AND_LINEARISE_DEPTH
    delete m_linearDepth;
    delete m_backgroundTexture;
#else
#endif
}

void WaterGraphNode::LandscapeUpdate(Device* device, const float dt, const glm::matrix& landscapeMatrix)
{
    m_vertexCBCopy.m_waterVars.m_time += dt;
    m_landscapeMatrix = landscapeMatrix;

    // - update the vcb & set PostProcess::UniformBufferData::m_dirty
    // - so when we call Graph::UpdateUniformBuffers() -> SubPass::UpdateUniformBuffers(), it is read and
    //   it will then MapUniformBuffer() the Material, copying the data to the Material's UniformBufferSlot::m_hostCurrData
    //   and set UniformBufferSlot::m_dirty
    // - finally, when we Device::SetMaterial(), the UniformBufferSlot::m_dirty flag is checked
    //   and we copy from UniformBufferSlot::m_hostCurrData to the live uniform buffer
    if (m_hasReflectPass)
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

void WaterGraphNode::UpdateScreenSize(Device* device)
{
    int downscale = m_halfResolutionDepthBuffer ? 2 : 1;
    unsigned int w = device->GetWidth()  / downscale;
    unsigned int h = device->GetHeight() / downscale;

    m_refractionPixelCBCopy.m_oneOverScreenSize = glm::vec2(1.0f / w, 1.0f / h);
    m_reflectionPixelCBCopy.m_oneOverScreenSize = glm::vec2(1.0f / w, 1.0f / h);
}

//void Water::Render(Device * device, const DirectX::XMMATRIX& matrix, Texture* target) const
void WaterGraphNode::RenderRefraction(Device* device) const
{
    ScopedDebugEvent marker(device, "Water");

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

        device->SetObjectRenderData(ObjectRenderData((glm::matrix&)m_landscapeMatrix));

        // refraction pass: simply overwrite pixels
        {
            ScopedDebugEvent marker(device, "Refraction");

            device->SetVertexBuffer(m_vertexBuffer);
            device->SetIndexBuffer(m_indexBuffer);

            device->DrawIndexed((uint)m_numIndices, 0, 0);
        }
    }
}

void WaterGraphNode::RenderReflection(Device* device) const
{
    device->SetObjectRenderData(ObjectRenderData((glm::matrix&)m_landscapeMatrix));

    {
        // reflection pass: additive blend
        {
            ScopedDebugEvent marker(device, "Reflection");

            device->SetVertexBuffer(m_vertexBuffer);
            device->SetIndexBuffer(m_indexBuffer);

            device->DrawIndexed((uint)m_numIndices, 0, 0);
        }
    }

    //

    char a[64];
    sprintf(a, "time: %.02f", m_vertexCBCopy.m_waterVars.m_time);
    DebugText::Queue2D(a, glm::vec3(0.0f, -1.0f, 0), glm::vec4(1, 1, 1, 1));
}
