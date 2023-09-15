// TODO:
// - Feature/ implementation has this as two separate cooperating passes, that's more sensible
// - this requires deferred renderer, as it uses 'diffuse' and 'lighting output' textures
//   potentially the thresholding could be done inside the lighting function
//   (though this complicates coupling)

#include "stdafx.h"
#include "Renderer/Pass/Effects/ToonShaderGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "RenderAPI/Device.h"

ToonShaderGraphNode::ToonShaderGraphNode(Device* device)
    : GraphNode("ToonShader")
{
    SetEnabled(false);

    m_outlineCB.m_normalMult = 0.35f;
    m_outlineCB.m_depthMult = 0.15f;
    m_outlineCB.m_outlineThreshold = 0.8f;

    m_outlineUB.Init("cbEffect", &m_outlineCB, sizeof(m_outlineCB));

    UpdateScreenSize(device);
}

bool ToonShaderGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1 // note: relies on deferred renderer; samples diffuse and normal
    GraphBuilder2::ResourceHandle hSource  = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    GraphBuilder2::ResourceHandle hDiffuse = builder.FindResourceByName("mainScene-diffuse"); // TODO: hack, pass scene name instead
    GraphBuilder2::ResourceHandle hNormal  = builder.FindResourceByName("mainScene-normal");  // TODO: hack, pass scene name instead
    GraphBuilder2::ResourceHandle hDepth   = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Depth);

    GraphBuilder2::ResourceHandle hLuma = builder.CreateFileInput("ToonLum.bmp");

    GraphBuilder2::ResourceHandle hShadingOutput = builder.CreateColourOutput("toonShadingOutput", 1, 1);
    GraphBuilder2::ResourceHandle hOutlineOutput = builder.CreateColourOutput("toonOutlineOutput", 1, 1);

    // first pass: toon shading. re-lights using threshold( lum(lighting_output) / lum(diffuse) )
    {
        TextureSamplerSetup toonLumSamplerSetup;
        toonLumSamplerSetup.m_interpolate = false;
        toonLumSamplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        toonLumSamplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        GraphBuilder2::PassSetup::InputRef toonInputRef("g_toonLumTexture", hLuma, ShaderType_Frag);
        toonInputRef.m_forceLinear = true;
        toonInputRef.m_samplerSetup = &toonLumSamplerSetup;

        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_lightingTexture", hSource, ShaderType_Frag)); // lit output
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_diffuseTexture", hDiffuse, ShaderType_Frag));
        setup.AddInput(toonInputRef);

        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hShadingOutput, GraphBuilder::LoadOp_DontCare));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("ToonShadingPixel.hlsl"));

        builder.AddPass("shading", setup);
    }

    // second pass: add outline by neighbour sampling, looking for normal and depth discontinuities
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hShadingOutput, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_normalTexture", hNormal, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_depthTexture",  hDepth, ShaderType_Frag, GraphBuilder2::PassSetup::Aspect::Depth));

        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutlineOutput, GraphBuilder::LoadOp_DontCare));
        setup.m_isResult = true;

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("ToonOutlinePixel.hlsl", &m_outlineUB));

        builder.AddPass("outline", setup);
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void ToonShaderGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    // first pass: toon shading. re-lights using threshold( lum(lighting_output) / lum(diffuse) )
    {
        GraphBuilder::PassSetup setup(templateData, "shading");

        TextureSamplerSetup toonLumSamplerSetup;
        toonLumSamplerSetup.m_interpolate = false;
        toonLumSamplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        toonLumSamplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        setup.AddFragColourPassInput(   "g_lightingTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        setup.AddFragColourPassInput(   "g_diffuseTexture",    "mainScene-diffuse"); // TODO: hack, pass scene name instead
        setup.AddFragFileInput(         "g_toonLumTexture",    "ToonLum.bmp", true, &toonLumSamplerSetup);

        setup.AddColourOutput("toonShaderOutput");

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("ToonShadingPixel.hlsl"));

        passSetups.push_back(setup);
    }

    // second pass: add outline by neighbour sampling, looking for normal and depth discontinuities
    {
        GraphBuilder::PassSetup setup(templateData, "outline");

        setup.AddFragColourPassInput("g_colourTexture", "toonShaderOutput");
        setup.AddFragColourPassInput("g_normalTexture", "mainScene-normal"); // TODO: hack, pass scene name instead
        setup.AddFragDepthPassInput ("g_depthTexture", GraphBuilder::PassSetup::AttachmentNameDepth);

        setup.AddColourOutput("toonOutlineOutput");
        setup.SetIsResult();

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("ToonOutlinePixel.hlsl", &m_outlineUB));

        passSetups.push_back(setup);
    }
}
#endif

void ToonShaderGraphNode::Update(const TemplateData& templateData)
{
    // TODO: could likely go in UpdateScreenSize() if we're sure tweak would also dirty it
    m_outlineUB.m_dirty = true;
}

void ToonShaderGraphNode::UpdateScreenSize(Device* device)
{
    m_outlineCB.m_pixelSize.x = 1.0f / (float)device->GetWidth();
    m_outlineCB.m_pixelSize.y = 1.0f / (float)device->GetHeight();
}
