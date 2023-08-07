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

void GodRaysGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    const char* occlusionTextureName = "GodRaysOcclusion";
    const char* blendTextureName = "GodRaysBlend";
    unsigned int effectW = templateData.m_width / 2;
    unsigned int effectH = templateData.m_height / 2;

#ifdef GODRAYS_LEGACY
    // clear occlusion buffer, render the glow texture at sun glow size StencilTest_IfClear (ie. mask out scene geometry)
    {
        GraphBuilder::PassSetup setup(templateData, "godrays-build-occlusion");
        setup.AddFragFileInput("g_colourTexture", "Glow.png");
        setup.AddColourOutput(occlusionTextureName, BlendMode_None, DeviceRenderTargetFormat_R_U8_Linear); // TODO: could be single channel?
        setup.AddDepthOutput(PassSetup::AttachmentNameDepth);
        setup.SetOutputLoadOp(LoadOp_Clear);
        setup.SetOutputClearColour(DirectX::XMFLOAT4(0, 0, 0, 0));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        setup.SetDynamicVertexData(&m_buildOcclusionVertexData);
        setup.SetDepthTest(false);
        setup.SetDepthWrite(false);
        setup.SetStencilTest(Pass::StencilTest_IfClear);
        passSetups.push_back(setup);
    }

    // use this texture as a mask and apply glow effect
    {
        GraphBuilder::PassSetup setup(templateData, "godrays-apply-glow");
        setup.AddFragColourPassInput("g_maskTexture", occlusionTextureName);
        setup.AddColourOutput(PassSetup::AttachmentNameSource, BlendMode_Add, Pass::LoadOp_Load); // use 'clear before draw' to visualise in renderdoc

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(ShaderData("GodRaysPixel.hlsl", &m_glowUB));

        setup.SetIsResult();
        passSetups.push_back(setup);
    }
#else
    // clear occlusion buffer, render the glow texture at sun glow size StencilTest_IfClear (ie. mask out scene geometry)
    {
        GraphBuilder::PassSetup setup(templateData, "godrays-build-occlusion");
        glm::vec4 zero(0);
        setup.AddFragFileInput("g_colourTexture", "Glow.png");
        setup.AddFragStencilPassInput("g_maskTexture", GraphBuilder::PassSetup::AttachmentNameDepth);
        setup.AddColourOutput(occlusionTextureName, BlendMode_None, GraphBuilder::LoadOp_Clear, DeviceRenderTargetFormat_R_U8_Linear, &zero);
        setup.SetSize(effectW, effectH);

        setup.SetVertShader("GodRaysBuildOcclusionVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("GodRaysBuildOcclusionPixel.hlsl", &m_maskUB));

        setup.SetDynamicVertexData(&m_buildOcclusionVertexData);
        passSetups.push_back(setup);
    }

    // use this texture as a mask and apply glow effect to another low resolution texture
    // tbh, we could probably make this a mono texture then multiply it by the sun colour in the final pass
    {
        GraphBuilder::PassSetup setup(templateData, "godrays-calc-glow");
        setup.AddFragColourPassInput("g_maskTexture", occlusionTextureName);
        setup.AddColourOutput(blendTextureName, BlendMode_None, GraphBuilder::LoadOp_DontCare, DeviceRenderTargetFormat_ARGB_U8);
        setup.SetSize(effectW, effectH);

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder::FragShaderData("GodRaysPixel.hlsl", &m_glowUB));

        passSetups.push_back(setup);
    }

    // now blend the low resolution texture to the full resolution source
    {
        GraphBuilder::PassSetup setup(templateData, "godrays-apply-glow");
        setup.AddFragColourPassInput("g_colourTexture", blendTextureName);
        setup.AddColourOutput(GraphBuilder::PassSetup::AttachmentNameSource, BlendMode_Add, GraphBuilder::LoadOp_Load);

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        setup.SetIsResult();
        passSetups.push_back(setup);
    }
#endif
}
