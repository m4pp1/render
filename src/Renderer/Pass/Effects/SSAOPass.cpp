// see comments in SSAOPixel.hlsl
// TODO:
// - search 'todo' below and in shader
// - both depth and normal sampler should use clamp addressing due to disk sample. check this

#include "stdafx.h"
#include "Renderer/Pass/Effects/SSAOPass.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"

const char* SSAOPass::g_randomTextureFilename = "RandomNormal.jpg";

#define SSAO_DOWNSCALE

SSAOPass::SSAOPass(Device* device, const bool startEnabled)
    : Pass("SSAO")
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

void SSAOPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
#ifdef SSAO_DOWNSCALE
    {
        SubPassSetup setup(templateData, "ssao-calc");

        setup.AddFragFileInput("g_randomTexture", g_randomTextureFilename, true);
        setup.AddFragDepthPassInput("g_depthTexture", SubPassSetup::AttachmentNameDepth);
        setup.AddFragDepthPassInput("g_normalTexture", "mainScene-normal"); // TODO: hack, pass scene name instead

        setup.AddColourOutput("ssaoTarget", BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_U8_Linear); // TODO: original also checked DEBUG_OUTPUT_POS_TEXTURE and wrote to m_testTexture

        setup.SetVertShader("DeferredLightingVertex.hlsl");
        setup.SetFragShader(Pass::FragShaderData("SSAOPixel.hlsl", &m_pixelUB, "DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS")); // TODO: defines are a fudge

        setup.SetSize(templateData.m_width / 2, templateData.m_height / 2); // changing the size causes a layout transition, for some reason?! i think because we can't use depth as an input+output in this case
        //setup.SetIsResult();

        subPassSetups.push_back(setup);
    }

    {
        SubPassSetup setup(templateData, "ssao-apply");
    
        setup.AddFragColourPassInput("g_colourTexture", "ssaoTarget");
        setup.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_Subtract, Pass::LoadOp_Load); // this should sample the input to the pass, not the subpass
        //setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth); // i think we need this to fudge the depth back into write << no, it's written in debug pass
    
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(Pass::FragShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
    
        setup.SetIsResult();
    
        subPassSetups.push_back(setup);
    }
#else
    SubPassSetup setup(templateData, "ssao-apply");

    setup.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
    setup.AddFragFileInput("g_randomTexture", g_randomTextureFilename, true);
    setup.AddFragDepthPassInput("g_depthTexture", SubPassSetup::AttachmentNameDepth);
    setup.AddFragDepthPassInput("g_normalTexture", "mainScene-normal"); // TODO: hack, pass scene name instead

    setup.AddColourOutput("ssaoTarget"); // TODO: original also checked DEBUG_OUTPUT_POS_TEXTURE and wrote to m_testTexture

    setup.SetVertShader("DeferredLightingVertex.hlsl");
    setup.SetFragShader(Pass::ShaderData("SSAOPixel.hlsl", &m_pixelUB, "SSAO_BLEND,DEFERRED_LIGHTING,DEFERRED_LIGHTING_FLOAT_NORMALS")); // TODO: defines are a fudge (except SSAO_BLEND)

    setup.SetIsResult();

    subPassSetups.push_back(setup);
#endif
}

void SSAOPass::Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions)
{
    m_pixelUB.m_dirty = true; // TODO: could likely go in UpdateScreenSize() if we're sure tweak would also dirty it
}

void SSAOPass::UpdateScreenSize(Device* device)
{
    m_pixelCB.g_screenSize.x = (float)device->GetWidth();
    m_pixelCB.g_screenSize.y = (float)device->GetHeight();
}
