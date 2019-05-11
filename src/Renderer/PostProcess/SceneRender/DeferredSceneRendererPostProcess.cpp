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

// use scissor rects, mostly helps when OptimiseLightStencilMesh disabled
// output looks weird in renderdoc, but if we hack the fragment shader we can see the scissor is working
const bool OptimiseLightScissor = true;

// use two pass stencil render: this means we only run the fragment shader for pixels within z range of the light
// when disabled we draw a fullscreen quad and run the lighting for all fragments
const bool OptimiseLightStencilMesh = true;

// if this is too low, then the lighting will get cut off at the edge this 
// low poly sphere we'll use for stencilling, 20 looked good. 16 is probably a bit conservative but looks about okay
const unsigned int LightSubdiv = 12;
const unsigned int HugeLightSubDiv = 32;

// this means we draw the light stencil slightly too large, 
// but hopefully accounts for the inaccuracies of a lower poly sphere.
// the higher the value, the more redundant pixels we shade, but we lower our vertex shader hit
const float LightRadiusMultiplier = 1.1f;

const DirectX::XMFLOAT3 s_quadVertexBuffer[4] =
{
    DirectX::XMFLOAT3(-1, -1, 0),
    DirectX::XMFLOAT3(-1,  1, 0),
    DirectX::XMFLOAT3(1, -1, 0),
    DirectX::XMFLOAT3(1,  1, 0),
};

DeferredSceneRenderPostProcess::DeferredSceneRenderPostProcess(const char* sceneName, DeviceRenderTargetFormat format, int downscale, const char* depthName, const bool hasSkyBox, PassChain* passChain)
    : SceneRenderPostProcess(sceneName, format, downscale, depthName, hasSkyBox)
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

    ShaderDefineVector genericDefines;
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING", "1");
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1"); // ideally would have only defined this if LIGHTING also defined, but too fidly, so code will need to ifdef both
    #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
    AddShaderDefineToVector(genericDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
    #endif

    m_stencilWritePipelineStateVariant.m_setStencilWrite = true;
    m_mainPassPipelineStateVariant.m_additionalFragDefines = genericDefines;
    m_applyPassPipelineStateVariant.m_additionalFragDefines = genericDefines;

    m_lightingConfig[LightingConfigID_Dir].AddDirLight();
    m_lightingConfig[LightingConfigID_Pos].AddPointLight();
}

void DeferredSceneRenderPostProcess::SetupGenericOutputPass(PassSetup& passSetup) const
{
    passSetup.AddColourOutput(m_diffuseName.c_str());
    passSetup.AddColourOutput(m_specularName.c_str());
    passSetup.AddColourOutput(m_normalName.c_str());
    passSetup.AddColourOutput(m_positionName.c_str());
    passSetup.AddDepthOutput(m_depthName);
    passSetup.ReduceSize(m_downscale);
}

void DeferredSceneRenderPostProcess::GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    char passName[256];

    {
        sprintf_s(passName, "%s-skybox", GetName());

        PassSetup passSetup(templateData, passName);
        SetupGenericOutputPass(passSetup);
        passSetup.SetRenderCallback(Callback_SkyBox);
        passSetup.SetIsMainPass(); // indicates we need LoadOp_Load and no shader/ubos created, not to be confused with PassChain::m_isMainPass which is legacy
        if (!m_hasSkyBox)
            passSetup.SetDoesNotWriteAllPixels();
        passSetups.push_back(passSetup);
    }

    {
        sprintf_s(passName, "%s-opqaue", GetName());

        PassSetup passSetup(templateData, passName);
        SetupGenericOutputPass(passSetup);
        passSetup.SetRenderCallback(Callback_Opaque);
        passSetup.SetDoesNotWriteAllPixels();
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

        passSetup.SetVertShader("DeferredLightingVertex.hlsl");
        passSetup.SetFragShader("DeferredLightingPixel.hlsl", nullptr, "LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING"); // cbLighting is set by default?
        // since we write all pixels, hopefully that'll mean we LoadOp_DontCare (check)
        passSetup.SetPipelineStateVariant(m_applyPassPipelineStateVariant); // we *could* do this manually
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
        passSetup.AddDepthOutput(m_depthName); // needs HACK_DEPTH_STENCIL_GENERAL (depth is input and output)

        passSetup.SetRenderCallback(Callback_Lighting);
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }

    {
        sprintf_s(passName, "%s-transparent", GetName());

        PassSetup passSetup(templateData, passName);
        passSetup.AddColourOutput(m_outputName.c_str(), BlendMode_Add); // note: despite setting add here, we'll still need add on any shaders we use in this pass
        passSetup.AddDepthOutput(m_depthName);
        passSetup.SetRenderCallback(Callback_Transparent);
        passSetup.SetDoesNotWriteAllPixels(); // unless we have a working skybox, can't guarantee we write all pixels
        passSetups.push_back(passSetup);
    }
}

void DeferredSceneRenderPostProcess::Attach()
{
    Device* device = Device::Get();

    // shaders
    std::shared_ptr<ShaderCode> vertShaderCode[num_PipeID];
    std::shared_ptr<ShaderCode> fragShaderCode[num_PipeID];

    for (int i = 0; i < num_PipeID; ++i)
    {
        ShaderCodeSetup vertSetup(ShaderType_Vert, "DeferredLightingVertex.hlsl");
        ShaderCodeSetup fragSetup(ShaderType_Frag, "DeferredLightingPixel.hlsl");
        LightingConfigID lightingConfigID = (i == PipeID_DirQuad) ? LightingConfigID_Dir : LightingConfigID_Pos;

        if (i == PipeID_PosMesh)
        {
            vertSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
            fragSetup.AddCommaDelimitedDefinesString("WORLD_SPACE");
        }

        fragSetup.AddCommaDelimitedDefinesString("DEFERRED_LIGHTING");
        fragSetup.AddCommaDelimitedDefinesString("LIGHTING,DIFFUSE_LIGHTING,SPECULAR_LIGHTING,AMBIENT_LIGHTING");

        vertShaderCode[i] = std::unique_ptr<ShaderCode>(device->Compile(vertSetup, &m_lightingConfig[lightingConfigID]));
        fragShaderCode[i] = std::unique_ptr<ShaderCode>(device->Compile(fragSetup, &m_lightingConfig[lightingConfigID]));
    }

    // layout
    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float3);

    std::shared_ptr<VertexLayout> layout = std::shared_ptr<VertexLayout>(device->CreateLayout(layoutSetup, vertShaderCode[0].get()));
    assert(layout->GetStructSize() == sizeof(DirectX::XMFLOAT3));

    // vertex buffers
    for (size_t i = 0; i < num_VBID; ++i)
    {
        VB& vb = m_VB[i];

        switch ((VBID)i)
        {
        case VBID_Quad:
            vb.m_numVertices = ARRAY_SIZE(s_quadVertexBuffer);
            vb.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), s_quadVertexBuffer, sizeof(DirectX::XMFLOAT3), ARRAY_SIZE(s_quadVertexBuffer), layout.get(), false);
            break;
        case VBID_Regular:
        case VBID_Huge:
            {
                int subdiv = (i == VBID_Huge) ? HugeLightSubDiv : LightSubdiv;
                size_t numBytesPerVertex;
                float* vertices = UnitSphere::CreateSphereVertices(subdiv, subdiv, false, vb.m_numVertices, false, numBytesPerVertex);

                vb.m_vertexBuffer = device->CreateVertexBuffer(ResourceName("lightVB"), vertices, (UINT)numBytesPerVertex, (UINT)vb.m_numVertices, layout.get(), false);

                delete[] vertices;
            }
        }
    }

    // pipelines
    for (int i = 0; i < num_PipeID; ++i)
    {
        PipelineStateSetup pipelineSetup(vertShaderCode[i], fragShaderCode[i], layout, DeviceTopology_TriStrip);

        if (i == PipeID_PosMesh)
        {
            pipelineSetup.m_rasterisation.m_cullMode = CullMode_Back; // cull back faces (ie. draw front faces)
            pipelineSetup.m_depthStencil.m_lightPass1 = true;
            pipelineSetup.m_defaultBlend.WriteMask = 0;
            m_pipe[i][0] = device->CreatePipelineState(ResourceName("LightPipelinePass0"), pipelineSetup);

            pipelineSetup.m_rasterisation.m_cullMode = CullMode_Front; // cull front faces (ie. draw back faces)
            pipelineSetup.m_depthStencil.m_lightPass1 = false;
            pipelineSetup.m_depthStencil.m_lightPass2 = true;
            pipelineSetup.m_defaultBlend.WriteMask = 0x0f;
            pipelineSetup.m_defaultBlend.AdditiveBlend = true;
            m_pipe[i][1] = device->CreatePipelineState(ResourceName("LightPipelinePass1"), pipelineSetup);
        }
        else
        {
            pipelineSetup.m_defaultBlend.AdditiveBlend = true;
            pipelineSetup.m_depthStencil.m_depthWrite = false;
            pipelineSetup.m_depthStencil.m_stencilTest = true;
            m_pipe[i][0] = device->CreatePipelineState(ResourceName("LightPipelineQuad"), pipelineSetup);
        }
    }

    // material
    // note: although we can get all these, we're playing a bit dangerous re: transitioning
    // it should be ok in this case as we've set them as inputs
    // but this is still definitely clunky << tbh, we could probably even pass the Material through
    MaterialSetup matSetup;
    matSetup.m_name = "lightMaterial";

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
    switch (callbackID)
    {
    case Callback_SkyBox:
        if (!m_hasSkyBox)
            device->ClearCurrentDepthStencil();
        device->PushPipelineStateVariant(m_mainPassPipelineStateVariant);
        m_scene->RenderPass(device, SceneRenderPass_SkyBox);
        device->PopPipelineStateVariant();
        break;

    case Callback_Opaque:
        device->PushPipelineStateVariant(m_mainPassPipelineStateVariant);
        device->PushPipelineStateVariant(m_stencilWritePipelineStateVariant);
        m_scene->RenderPass(device, SceneRenderPass_Opaque);
        device->PopPipelineStateVariant();
        device->PopPipelineStateVariant();
        break;

    case Callback_Lighting:
        RenderLights(device);
        break;

    case Callback_Transparent:
        m_scene->RenderPass(device, SceneRenderPass_Transparent);
        break;
    }
}

void DeferredSceneRenderPostProcess::RenderLights(Device* device)
{
    // placeholder hack!
    if (!m_attached)
    {
        Attach();
        m_attached = true;
    }

    // run through the lights
    const Light* currLight = &m_deferredLights[0];
    const Light* tailLight = &m_deferredLights[m_numDeferredLights];
    for (; currLight < tailLight; ++currLight)
    {
        // set position (clearly some confusion here ;P)
        float scale = currLight->m_radius * LightRadiusMultiplier;
        DirectX::XMMATRIX sphereMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        sphereMatrix *= DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3((const DirectX::XMFLOAT3*) & currLight->m_vector));

        ObjectRenderData objectRenderData(sphereMatrix);
        device->SetObjectRenderData(objectRenderData);

        // lighting config
        const LightingConfig& lightingConfig = m_lightingConfig[currLight->m_isPoint ? LightingConfigID_Pos : LightingConfigID_Dir];

        device->SetGlobalLights(DirectX::XMFLOAT3(0, 0, 0), currLight, 1, &lightingConfig, OptimiseLightScissor);

        // set vb (clearly, if we sort by type, we can reduce these calls)
        assert(currLight->m_isPoint);
        VBID vbid = VBID_Quad;
        if (OptimiseLightStencilMesh)
            vbid = (currLight->m_radius < 500.0f) ? VBID_Regular : VBID_Huge;
        else
            vbid = VBID_Quad;

        const VB& vb = m_VB[vbid];
        device->SetVertexBuffer(vb.m_vertexBuffer); // nb. no index buffer required

        // passes
        PipeID pipe;
        if (OptimiseLightStencilMesh)
            pipe = currLight->m_isPoint ? PipeID_PosMesh : PipeID_DirQuad;
        else
            pipe = currLight->m_isPoint ? PipeID_PosQuad : PipeID_DirQuad;

        if (pipe == PipeID_PosMesh)
        {
            for (size_t pass = 0; pass < MaxLightPass; ++pass)
            {
                device->SetPipelineState(m_pipe[pipe][pass]);
                device->SetMaterial(m_lightMaterial);

                device->Draw((UINT)vb.m_numVertices, 0);
            }
        }
        else
        {
            device->SetPipelineState(m_pipe[pipe][0]);
            device->SetMaterial(m_lightMaterial);

            device->Draw((UINT)vb.m_numVertices, 0);
        }
    }
}
