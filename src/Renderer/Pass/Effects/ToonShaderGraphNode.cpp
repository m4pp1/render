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
