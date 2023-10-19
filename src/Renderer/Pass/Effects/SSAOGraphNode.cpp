// see comments in SSAOPixel.hlsl
// TODO:
// - search 'todo' below and in shader
// - both depth and normal sampler should use clamp addressing due to disk sample. check this

#include "stdafx.h"
#include "Renderer/Pass/Effects/SSAOGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"

const char* SSAOGraphNode::g_randomTextureFilename = "base/RandomNormal.jpg";

#define SSAO_DOWNSCALE

SSAOGraphNode::SSAOGraphNode(Device* device, const bool startEnabled)
    : GraphNode("SSAO")
{
    SetEnabled(startEnabled);

    // TODO: this is a bit clunky, same issue in Terrain.cpp
    // we don't have access to a 'Material's 'Texture's
    TextureSetup texSetup;
    texSetup.Init(g_randomTextureFilename);
    Texture* randomNormalTexture = TextureManager::Load(texSetup);

    m_pixelCB.g_randomTextureSize.x = (float)randomNormalTexture->GetWidth();
    m_pixelCB.g_randomTextureSize.y = (float)randomNormalTexture->GetHeight();
    m_pixelCB.g_scale = 1.0f;
    m_pixelCB.g_bias = 0.73f;//0.01f;
    m_pixelCB.g_sampleRadius = 2.0f;//0.05f; (this is already divided by z, so it probably doesn't need to be so small)
    m_pixelCB.g_intensity = 0.32f;
    UpdateScreenSize(device);

    m_pixelUB.Init("cbEffect", &m_pixelCB, sizeof(m_pixelCB));

    RegisterRangedFloat("PostProc.SSAO.sampleRadius (radius around the point to sample, will be divided by z)", m_pixelCB.g_sampleRadius, 0.01f, 2);
    RegisterRangedFloat("PostProc.SSAO.bias (higher values reduce use of normal)", m_pixelCB.g_bias, 0, 1);
    RegisterRangedFloat("PostProc.SSAO.scale (higher values reduce use of distance)", m_pixelCB.g_scale, 0, 1);
    RegisterRangedFloat("PostProc.SSAO.intensity (final multiplier)", m_pixelCB.g_intensity, 0, 1);

    TextureManager::Free(randomNormalTexture);
}

void SSAOGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    #ifdef SSAO_DOWNSCALE
    const bool downscale = true;
    #else
    const bool downscale = false;
    #endif
    const bool singlePass = !downscale;

    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hDepth = builderParams.GetDepth();
    GraphBuilder2::ResourceHandle hNormal = builderParams.GetSceneAlias(GraphBuilder2::Scene::Main, GraphBuilder2::SceneOutput::DeferredNormals);

    GraphBuilder2::ResourceHandle hRandom = builder.CreateFileInput(g_randomTextureFilename);
    GraphBuilder2::InputRef random("g_randomTexture", hRandom, ShaderType_Frag);
    random.m_forceLinear = true;

    GraphBuilder2::ResourceHandle hTemp;

    // calculate
    // - if single pass, we'll read the input and blend directly to our new output
    // - if multi-pass,  we'll create a new target, then blend it into the original
    {
        GraphBuilder2::PassSetup setup;

        GraphBuilder2::ResourceHandle hTarget;
        if (singlePass)
        {
            setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSource, ShaderType_Frag));

            hTarget = builder.CreateColourOutput("ssaoTarget", 1, 1);
        }
        else
        {
            GraphBuilder2::Scale halfScale = GraphBuilder2::Scale::FromDivisor(2.0f);
            hTemp = builder.CreateColourOutput("ssaoTemp", 1, 1, DeviceRenderTargetFormat_R_U8_Linear, &halfScale);
        }

        setup.AddInput(random);
        setup.AddInput(GraphBuilder2::InputRef("g_depthTexture", hDepth, ShaderType_Frag, GraphBuilder2::Aspect::Depth));
        setup.AddInput(GraphBuilder2::InputRef("g_normalTexture", hNormal, ShaderType_Frag));

        setup.AddOutput(GraphBuilder2::OutputRef(singlePass ? hTarget : hTemp, LoadOp::DontCare));

        std::string ssaoDefines("DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS"); // TODO: defines are a fudge
        if (singlePass)
            ssaoDefines.append(",SSAO_BLEND");
        setup.SetVertShader("DeferredLightingVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("SSAOPixel.hlsl", &m_pixelUB, ssaoDefines.c_str())); 

        setup.m_isResult = singlePass;

        builder.AddPass(singlePass ? "ssao-singlepass" : "ssao-calc", setup);
    }

    // apply back to the *original* source
    if (singlePass == false)
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hTemp, ShaderType_Frag));

        setup.AddOutput(GraphBuilder2::OutputRef(hSource, LoadOp::Load, BlendMode_Subtract));
        //setup.AddOutput(GraphBuilder2::OutputRef(hDepth, LoadOp::Load)); // i think we need this to fudge the depth back into write << no, it's written in debug pass

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));

        setup.m_isResult = true;

        builder.AddPass("ssao-apply", setup);
    }
}

void SSAOGraphNode::Update(const TemplateData& templateData)
{
    m_pixelUB.m_dirty = true; // TODO: could likely go in UpdateScreenSize() if we're sure tweak would also dirty it
}

void SSAOGraphNode::UpdateScreenSize(Device* device)
{
    m_pixelCB.g_screenSize.x = (float)device->GetWidth();
    m_pixelCB.g_screenSize.y = (float)device->GetHeight();
}
