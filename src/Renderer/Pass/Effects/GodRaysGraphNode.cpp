#include "stdafx.h"
#include "Renderer/Pass/Effects/GodRaysGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Maths/MiscGLM.h"

extern GraphNode::Vertex s_quadVertexBuffer[4]; // cheeky extern to GraphPass.cpp

//#define GODRAYS_LEGACY

GodRaysGraphNode::GodRaysGraphNode() 
    : GraphNode("GodRays")
    , m_sunGlareScale(0.1f)
{
    m_buildOcclusionVertexData.m_data = m_buildOcclusionVertices;

    m_maskUB.Init("cbEffect", &m_maskCB, sizeof(m_maskCB));

    m_glowCB.m_exposure = 0.2f;
    m_glowCB.m_colour = glm::vec3(1.0f, 0.8f, 0);
    m_glowUB.Init("cbEffect", &m_glowCB, sizeof(m_glowCB));

    RegisterRangedFloat ("PostProc.GodRays.SunGlareScale",  m_sunGlareScale, 0, 1);
    RegisterRangedFloat ("PostProc.GodRays.Exposure",       m_glowCB.m_exposure, 0, 1);
    RegisterRangedFloat3("PostProc.GodRays.Colour",         m_glowCB.m_colour, TweakClass::AxisType_RGB, 0, 1);
}

void GodRaysGraphNode::Begin(Device* device)
{
    Camera* camera = device->GetCamera();
    const glm::matrix& viewMatrix = camera->GetViewMatrix();
    const glm::matrix& projMatrix = camera->GetProjMatrix();
    glm::matrix viewProjMatrix = glm::mul(viewMatrix, projMatrix);

    UpdateOcclusionVertexBuffer(viewProjMatrix, camera->GetAspect());
    UpdateOcclusionConstantBuffer(device);
    UpdateGlowConstantBuffer(viewProjMatrix);
}

void GodRaysGraphNode::UpdateOcclusionVertexBuffer(const glm::matrix& viewProj, const float cameraAspect)
{
    for (unsigned int i = 0; i < 4; ++i)
    {
        glm::vec3 offset = s_quadVertexBuffer[i].pos;
        Vertex& out = m_buildOcclusionVertices[i];

        offset.x *= m_sunGlareScale;
        offset.y *= m_sunGlareScale;

        offset.y *= cameraAspect;

        out.pos = glm::transform(m_sunPosition, viewProj) + offset;
        out.uv = s_quadVertexBuffer[i].uv;
    }

    m_buildOcclusionVertexData.m_dirty = true;
}

void GodRaysGraphNode::UpdateOcclusionConstantBuffer(Device* device)
{
    m_maskCB.m_screenSize.x = (float)device->GetWidth();
    m_maskCB.m_screenSize.y = (float)device->GetHeight();
    m_maskUB.m_dirty = true;
}

void GodRaysGraphNode::UpdateGlowConstantBuffer(const glm::matrix& viewProj)
{
    // transform sun position to screen space
    glm::vec3 sunVec = glm::transform(m_sunPosition, viewProj); // TODO: better off just making m_sunPosition a vec4 with .w=1?

    // screen space -> uv space
    float x = sunVec.x;
    float y = sunVec.y;

    x = (x * 0.5f) + 0.5f;
    y = (y * 0.5f) + 0.5f;

    m_glowCB.m_sunPositionScreen.x = x;
    m_glowCB.m_sunPositionScreen.y = 1.0f - y;
    m_glowUB.m_dirty = true;
}

void GodRaysGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hDepth = builderParams.GetDepth();

    GraphBuilder2::ResourceHandle hGlow = builder.CreateFileInput("base/Glow.png");

    #ifdef GODRAYS_LEGACY
    GraphBuilder2::ResourceHandle hGlowMaskedByStencil = builder.CreateColourOutput("GodRaysOcclusion", 1, 1, DeviceRenderTargetFormat_R_U8_Linear);

    // clear occlusion buffer, render the glow texture at sun glow size StencilTest_IfClear (ie. mask out scene geometry)
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hGlow, ShaderType_Frag));

        glm::vec4 zero(0);
        GraphBuilder2::OutputRef colourOutput(hGlowMaskedByStencil, LoadOp::Clear);
        colourOutput.m_clearColour = &zero; // TODO: passing a non-null pointer means "use something other than the default scene colour", would be nice if there was a less clunky way of achieving this
        setup.AddOutput(colourOutput);

        setup.AddOutput(GraphBuilder2::OutputRef(hDepth, LoadOp::Load)); // strictly: not really an output, but we use it for depth/stencil ops

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        setup.SetDynamicVertexData(&m_buildOcclusionVertexData);
        setup.m_depthStencil.m_depthTest = false;
        setup.m_depthStencil.m_depthWrite = false;
        setup.m_depthStencil.m_stencilPassIfClear = true;

        builder.AddPass("godrays-build-occlusion", setup);
    }

    // use this texture as a mask and apply glow effect
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_maskTexture", hGlowMaskedByStencil, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(hSource, LoadOp::Load, BlendMode_Add)); // use 'clear before draw' to visualise in renderdoc

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("GodRaysPixel.hlsl", &m_glowUB));
        setup.m_isResult = true;

        builder.AddPass("godrays-apply-glow", setup);
    }
    #else
    GraphBuilder2::Scale halfScale = GraphBuilder2::Scale::FromDivisor(2.0f);
    GraphBuilder2::ResourceHandle hGlowMaskedByStencil = builder.CreateColourOutput("GodRaysOcclusion", 1, 1, DeviceRenderTargetFormat_R_U8_Linear, &halfScale);

    GraphBuilder2::ResourceHandle hGlowOutput = builder.CreateColourOutput("GodRaysBlend", 1, 1, DeviceRenderTargetFormat_ARGB_U8, &halfScale);

    // clear occlusion buffer, render the glow texture at sun glow size StencilTest_IfClear (ie. mask out scene geometry)
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hGlow, ShaderType_Frag));
        setup.AddInput(GraphBuilder2::InputRef("g_maskTexture", hDepth, ShaderType_Frag, GraphBuilder2::Aspect::Stencil));

        glm::vec4 zero(0);
        GraphBuilder2::OutputRef output(hGlowMaskedByStencil, LoadOp::Clear);
        output.m_clearColour = &zero;
        setup.AddOutput(output);

        setup.SetVertShader("GodRaysBuildOcclusionVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("GodRaysBuildOcclusionPixel.hlsl", &m_maskUB));

        setup.SetDynamicVertexData(&m_buildOcclusionVertexData);

        builder.AddPass("godrays-build-occlusion", setup);
    }

    // use this texture as a mask and apply glow effect to another low resolution texture
    // tbh, we could probably make this a mono texture then multiply it by the sun colour in the final pass
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_maskTexture", hGlowMaskedByStencil, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(hGlowOutput, LoadOp::DontCare));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("GodRaysPixel.hlsl", &m_glowUB));

        builder.AddPass("godrays-calc-glow", setup);
    }

    // now blend the low resolution texture to the full resolution source
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hGlowOutput, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::OutputRef(hSource, LoadOp::Load, BlendMode_Add));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        setup.m_isResult = true;

        builder.AddPass("godrays-apply-glow", setup);
    }
    #endif
}
