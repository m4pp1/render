// TODO:
// - Feature/ implementation has this as two separate cooperating passes, that's more sensible
// - this requires deferred renderer, as it uses 'diffuse' and 'lighting output' textures
//   potentially the thresholding could be done inside the lighting function
//   (though this complicates coupling)

#include "stdafx.h"
#include "Renderer/Pass/Effects/ToonShaderGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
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

void ToonShaderGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    // note: relies on deferred renderer; samples diffuse and normal
    GraphBuilder2::ResourceHandle hSource  = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hDiffuse = builderParams.GetSceneAlias(GraphBuilder2::Scene::Main, GraphBuilder2::SceneOutput::DeferredDiffuse);
    GraphBuilder2::ResourceHandle hNormal  = builderParams.GetSceneAlias(GraphBuilder2::Scene::Main, GraphBuilder2::SceneOutput::DeferredNormals);
    GraphBuilder2::ResourceHandle hDepth   = builderParams.GetDepth();

    GraphBuilder2::ResourceHandle hLuma = builder.CreateFileInput("base/ToonLum.bmp");

    GraphBuilder2::ResourceHandle hShadingOutput = builder.CreateColourOutput("toonShadingOutput", 1, 1);
    GraphBuilder2::ResourceHandle hOutlineOutput = builder.CreateColourOutput("toonOutlineOutput", 1, 1);

    // first pass: toon shading. re-lights using threshold( lum(lighting_output) / lum(diffuse) )
    {
        TextureSamplerSetup toonLumSamplerSetup;
        toonLumSamplerSetup.m_interpolate = false;
        toonLumSamplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
        toonLumSamplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

        GraphBuilder2::InputRef toonInputRef("g_toonLumTexture", hLuma, ShaderType_Frag);
        toonInputRef.m_forceLinear = true;
        toonInputRef.m_samplerSetup = &toonLumSamplerSetup;

        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_lightingTexture", hSource, ShaderType_Frag)); // lit output
        setup.AddInput(GraphBuilder2::InputRef("g_diffuseTexture", hDiffuse, ShaderType_Frag));
        setup.AddInput(toonInputRef);

        setup.AddOutput(GraphBuilder2::OutputRef(hShadingOutput, LoadOp::DontCare));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("ToonShadingPixel.hlsl"));

        builder.AddPass("shading", setup);
    }

    // second pass: add outline by neighbour sampling, looking for normal and depth discontinuities
    {
        GraphBuilder2::PassSetup setup;
        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hShadingOutput, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::InputRef("g_normalTexture", hNormal, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::InputRef("g_depthTexture",  hDepth, ShaderType_Frag, GraphBuilder2::Aspect::Depth));

        setup.AddOutput(GraphBuilder2::OutputRef(hOutlineOutput, LoadOp::DontCare));
        setup.m_isResult = true;

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("ToonOutlinePixel.hlsl", &m_outlineUB));

        builder.AddPass("outline", setup);
    }
}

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
