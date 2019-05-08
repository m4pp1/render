#include "stdafx.h"
#include "Renderer/PostProcess/SceneRender/DeferredSceneRendererPostProcess.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h" // aside: are VertexShader and PixelShader now obsolete?
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/PostProcess/PassChain.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/DeviceOptions.h"
#include "Renderer/Mesh/UnitSphere.h"

// if this is too low, then the lighting will get cut off at the edge this 
// low poly sphere we'll use for stencilling, 20 looked good. 16 is probably a bit conservative but looks about okay
const unsigned int LightSubdiv = 12;
const unsigned int HugeLightSubDiv = 32;

#define USE_LIGHT_UBO // we need this on dx for gProjection

#ifdef OPT_LIGHT_SCISSOR
#else
DirectX::XMFLOAT3 s_quadVertexBuffer[4] =
{
    DirectX::XMFLOAT3(-1, -1, 0),
    DirectX::XMFLOAT3(-1,  1, 0),
    DirectX::XMFLOAT3(1, -1, 0),
    DirectX::XMFLOAT3(1,  1, 0),
};
#endif

DeferredSceneRenderPostProcess::DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, PassChain* passChain)
    : SceneRenderPostProcess(sceneName, format, downscale, depthName)
    , m_passChain(passChain)
    , m_attached(false)
{
    char bufferName[256];

    sprintf_s(bufferName, "%s-diffuse", sceneName);
    m_diffuseName = bufferName;

    sprintf_s(bufferName, "%s-specular", sceneName);
    m_specularName = bufferName;

    sprintf_s(bufferName, "%s-normal", sceneName);
    m_normalName = bufferName;

    sprintf_s(bufferName, "%s-pos", sceneName);
    m_positionName = bufferName;

    sprintf_s(bufferName, "%s-lit", sceneName);
    m_outputName = bufferName;

    m_depthCopyName = std::string(m_depthName) + "-copy";

    m_lightVertUB.Init(&m_lightVertCB, sizeof(m_lightVertCB));

    ShaderDefineVector genericDefines;
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING", "1");
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1"); // ideally would have only defined this if LIGHTING also defined, but too fidly, so code will need to ifdef both
    #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
    #endif

    m_mainPassPipelineStateVariant.m_additionalFragDefines = genericDefines;
    m_mainPassPipelineStateVariant.RebuildHash();

    m_applyPassPipelineStateVariant.m_additionalFragDefines = genericDefines;
    m_applyPassPipelineStateVariant.RebuildHash();
}

void DeferredSceneRenderPostProcess::Update(const DeferredSceneRenderPostProcess::TemplateData& templateData)
{
    if (m_camera) // guard: startup calls us before Configure() has been called
    {
        m_lightVertCB.m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, m_camera->GetProjMatrix()));
        m_lightVertCB.m_matProjection = DirectX::XMMatrixTranspose(m_camera->GetProjMatrix());
        m_lightVertUB.m_dirty = true;
    }
}

void DeferredSceneRenderPostProcess::GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    char passName[256];

    {
        sprintf_s(passName, "%s-main", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourOutput(m_diffuseName.c_str());
        passSetup.AddColourOutput(m_specularName.c_str());
        passSetup.AddColourOutput(m_normalName.c_str());
        passSetup.AddColourOutput(m_positionName.c_str());
        passSetup.AddDepthOutput(m_depthName);
        passSetup.SetRenderCallback(Callback_MainScene);
        passSetup.SetPipelineStateVariant(m_mainPassPipelineStateVariant);
        passSetup.SetIsMainPass(); // indicates we need LoadOp_Load and no shader/ubos created, not to be confused with PassChain::m_isMainPass which is legacy
        passSetup.SetDoesNotWriteAllPixels(); // unless we have a working skybox, can't guarantee we write all pixels
        passSetup.ReduceSize(m_downscale);
        passSetups.push_back(passSetup);
    }

    {
        sprintf_s(passName, "%s-applyLightGlobal", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourInput(m_diffuseName.c_str());
        passSetup.AddColourInput(m_specularName.c_str());
        passSetup.AddColourInput(m_normalName.c_str());
        passSetup.AddDepthInput(m_depthName); // TODO: see https://www.reddit.com/r/vulkan/comments/7k64qi/image_layout_for_readonly_depth_and_writable/

        passSetup.AddColourOutput(m_outputName.c_str());
        passSetup.AddDepthOutput(m_depthName); // needs HACK_DEPTH_STENCIL_GENERAL

        char posOutName[256];
        sprintf_s(posOutName, "%s-posout", GetName()); // DEFERRED_LIGHTING_DEBUG_POS_BUFFER (nb. which is set globally currently)
        passSetup.AddColourOutput(posOutName);

        passSetup.SetVertShader("DeferredLightingVertex.hlsl", &m_lightVertUB);
        passSetup.SetFragShader("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING"); // cbLighting is set by default?
        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        passSetup.SetPipelineStateVariant(m_applyPassPipelineStateVariant);
        passSetups.push_back(passSetup);
    }

    // TODO: apply deferred light pass (likely we'll move the above to a helper and reuse lots). nb. needs to be additive, for example
    {
        sprintf_s(passName, "%s-applyLightCustom", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourInput(m_diffuseName.c_str());
        passSetup.AddColourInput(m_specularName.c_str());
        passSetup.AddColourInput(m_normalName.c_str());
        passSetup.AddDepthInput(m_depthName);

        passSetup.AddColourOutput(m_outputName.c_str(), BlendMode_Add); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        passSetup.AddDepthOutput(m_depthName); // needs HACK_DEPTH_STENCIL_GENERAL

        passSetup.SetRenderCallback(Callback_Lighting);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }
}

void DeferredSceneRenderPostProcess::Attach()
{
    Device* device = Device::Get();

    // TODO: very placeholder
    m_lightingConfig.AddPointLight();

    // shaders
    ShaderCodeSetup vertSetup(ShaderType_Vert, "DeferredLightingVertex.hlsl");
    ShaderCodeSetup fragSetup(ShaderType_Frag, "DeferredLightingPixel.hlsl");

#ifdef OPT_LIGHT_SCISSOR
    vertSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
    fragSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
#endif

    fragSetup.AddCommaDelimitedDefinesString("DEFERRED_LIGHTING");

    fragSetup.AddCommaDelimitedDefinesString("LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING");

    std::shared_ptr<ShaderCode> vertShaderCode = std::unique_ptr<ShaderCode>(device->Compile(vertSetup, &m_lightingConfig));
    std::shared_ptr<ShaderCode> fragShaderCode = std::unique_ptr<ShaderCode>(device->Compile(fragSetup, &m_lightingConfig));

    // layout
    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(DirectX::XMFLOAT3));

    // vertex buffers
    for (size_t i = 0; i < num_SphereID; ++i)
    {
        Sphere& sphere = m_sphere[i];

#ifdef OPT_LIGHT_SCISSOR
        int subdiv = (i == SphereID_Huge) ? HugeLightSubDiv : LightSubdiv;
        size_t numBytesPerVertex;
        float* vertices = UnitSphere::CreateSphereVertices(subdiv, subdiv, false, sphere.m_numVertices, false, numBytesPerVertex);

        sphere.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), vertices, (UINT)numBytesPerVertex, (UINT)sphere.m_numVertices, layout.get(), false);

        delete[] vertices;
#else
        sphere.m_numVertices = ARRAY_SIZE(s_quadVertexBuffer);
        sphere.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), s_quadVertexBuffer, sizeof(DirectX::XMFLOAT3), ARRAY_SIZE(s_quadVertexBuffer), layout.get(), false);
#endif
    }

    // pipelines
    PipelineStateSetup pipelineSetup(vertShaderCode, fragShaderCode, layout, DeviceTopology_TriStrip);

#ifdef OPT_LIGHT_SCISSOR
    pipelineSetup.m_rasterization.m_cullMode = CullMode_Back; // cull back faces (ie. draw front faces)
    pipelineSetup.m_depthStencil.m_lightPass1 = true;
    m_lightPipeline[0] = device->CreatePipelineState(ResourceName("LightPipeline0"), pipelineSetup);

    pipelineSetup.m_rasterization.m_cullMode = CullMode_Front; // cull front faces (ie. draw back faces)
    pipelineSetup.m_depthStencil.m_lightPass1 = false;
    pipelineSetup.m_depthStencil.m_lightPass2 = true;
    pipelineSetup.m_defaultBlend.WriteMask = 0;
    m_lightPipeline[1] = device->CreatePipelineState(ResourceName("LightPipeline1"), pipelineSetup);
#else
    pipelineSetup.m_defaultBlend.AdditiveBlend = true;
    pipelineSetup.m_depthStencil.m_depthWrite = false;
    pipelineSetup.m_depthStencil.m_stencilTest = true;
    m_lightPipeline = device->CreatePipelineState(ResourceName("LightPipeline"), pipelineSetup);
#endif

    // material
    // note: although we can get all these, we're playing a bit dangerous re: transitioning
    // it should be ok in this case as we've set them as inputs
    // but this is still definitely clunky
    MaterialSetup matSetup;
    matSetup.m_name = "lightMaterial";
#ifdef USE_LIGHT_UBO
    matSetup.AddConstantBuffer(Device::VertexConstantBufferID_PostProcess, ShaderType_Vert, &m_lightVertCB, sizeof(m_lightVertCB)); // i don't think we actually need this, but probably need a Material
#endif

    {
        MaterialTextureSetup texSetup(0);
        texSetup.m_existingTexture = m_passChain->GetTexture(m_diffuseName);
        matSetup.SetTexture(ShaderType_Frag, texSetup);
    }

    {
        MaterialTextureSetup texSetup(1);
        texSetup.m_existingTexture = m_passChain->GetTexture(m_specularName);
        matSetup.SetTexture(ShaderType_Frag, texSetup);
    }

    {
        MaterialTextureSetup texSetup(2);
        texSetup.m_existingTexture = m_passChain->GetTexture(m_normalName);
        matSetup.SetTexture(ShaderType_Frag, texSetup);
    }

    {
        MaterialTextureSetup texSetup(3);
        texSetup.m_existingTexture = m_passChain->GetTexture(m_depthName);
        matSetup.SetTexture(ShaderType_Frag, texSetup);
    }

    m_lightMaterial = device->CreateMaterial(matSetup);
}

// previous flow was 
// - render.cpp's SetDeferredLights()
// - ViewLighting::SetDeferredLights() [along with SetGlobalLights()]
// - ViewLighting::SetOnDevice(Device*)
// - Device::SetDeferredLights()
//   m_frameViewVars->m_deferredLighting->SetDeferredLights(lights, numLights);
// for now i'll go simpler and just call here from render.cpp, tbh that's fairly clean anyway
void DeferredSceneRenderPostProcess::SetDeferredLights(const Light* lights, const size_t numLights)
{
    size_t numLightsClipped = std::min(numLights, MaxDeferredLights);

    memcpy(m_deferredLights, lights, sizeof(Light) * numLightsClipped);
    m_numDeferredLights = numLightsClipped;
}

void DeferredSceneRenderPostProcess::Render(Device* device, Material* material, const int callbackID)
{
    if (callbackID == Callback_MainScene)
        return SceneRenderPostProcess::Render(device, material, callbackID);

    // placeholder hack!
    if (!m_attached)
    {
        Attach();
        m_attached = true;
    }

    // fill lighting constant buffer with data we set in Update()
#ifdef USE_LIGHT_UBO
    void* lightCB = device->Map(m_lightMaterial, ShaderType_Vert, Device::VertexConstantBufferID_PostProcess);
    memcpy(lightCB, &m_lightVertCB, sizeof(m_lightVertCB));
    device->Unmap(m_lightMaterial, ShaderType_Vert, Device::VertexConstantBufferID_PostProcess);
#endif

    // run through the lights
    const Light* currLight = &m_deferredLights[0];
    const Light* tailLight = &m_deferredLights[m_numDeferredLights];
    for (; currLight < tailLight; ++currLight)
    {
        // set position (clearly some confusion here ;P)
        float scale = currLight->m_radius;
        DirectX::XMMATRIX sphereMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        sphereMatrix *= DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3((const DirectX::XMFLOAT3*) & currLight->m_vector));

        ObjectRenderData objectRenderData(sphereMatrix);
        device->SetObjectRenderData(objectRenderData);

        bool useScissor = false;
        device->SetGlobalLights(DirectX::XMFLOAT3(0, 0, 0), currLight, 1, /*&m_pixelShaderLightingConfig[shader]*/&m_lightingConfig, useScissor);

        // set vb (clearly, if we sort by type, we can reduce these calls)
        assert(currLight->m_isPoint);
        SphereID sphereID;
        if (currLight->m_radius < 500.0f)
            sphereID = SphereID_Regular;
        else
            sphereID = SphereID_Huge;

        Sphere& sphere = m_sphere[sphereID];
        device->SetVertexBuffer(sphere.m_vertexBuffer); // nb. no index buffer required

        // passes
#ifdef OPT_LIGHT_SCISSOR
        for (size_t pass = 0; pass < NumLightPass; ++pass)
        {
            device->SetPipelineState(m_lightPipeline[pass]);

            // TODO: set the light matrix (complicated, due to buffer reuse. ideally we should use pushconstants instead)

            device->Draw((UINT)m_numVertices, 0);

        }
#else
        device->SetPipelineState(m_lightPipeline);
        device->SetMaterial(m_lightMaterial);

        device->Draw((UINT)sphere.m_numVertices, 0);
#endif
    }
}
