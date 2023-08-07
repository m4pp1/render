// strictly: this needs scenes with a skybox, or both:
// - SkySphere added in render.cpp
// - WriteVelocityInSkyBox in DeferredSceneRenderPass.cpp

#include "stdafx.h"
#include "Renderer/Pass/Effects/TAAGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "Renderer/View/View.h"

#define TAA_JITTER
#define TAA_BLUR
#define TAA_DOUBLE_BUFFER

TAAGraphNode::TAAGraphNode(View* view)
    : GraphNode("TAA")
    , m_view(view)
    , m_frame(0)
{
    m_CB.m_blurMaxSpeed = 0.02f;
    m_CB.m_jitterMaxDist = 0.005f;
    m_UB.Init("cbEffect", &m_CB, sizeof(m_CB));

    RegisterRangedFloat("PostProc.TAA.BlurMaxDist", m_CB.m_blurMaxSpeed, 0.01f, 0.02f);
    RegisterRangedFloat("PostProc.TAA.JitterMaxDist", m_CB.m_jitterMaxDist, 0.005f, 0.05f);
}

void TAAGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    std::string defines;
    #ifdef TAA_JITTER
    defines.append("TAA_JITTER,");
    #endif
    #ifdef TAA_BLUR
    defines.append("TAA_BLUR,");
    #endif
    if (VelocityU8)
        defines.append("VELOCITY_U8");

    #ifdef TAA_DOUBLE_BUFFER
    const char* bufferNames[2] = { "taa-history0", "taa-history1" };

    // first frame only: populate 'odd frame'
    {
        GraphBuilder::PassSetup pass(templateData, "taa-init");
        pass.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        pass.AddColourOutput(bufferNames[1], BlendMode_None, GraphBuilder::LoadOp_DontCare);
        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader("CopyPixel.hlsl");
        pass.SetOneShot();
        passSetups.push_back(pass);
    }

    // even frames
    {
        GraphBuilder::PassSetup pass(templateData, "taa-apply-even");
        pass.AddFragColourPassInput("g_currFrameTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        pass.AddFragColourPassInput("g_prevFrameTexture", bufferNames[1]);
        pass.AddFragColourPassInput("g_velocityTexture", "mainScene-velocity");

        pass.AddColourOutput(bufferNames[0]);

        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader(GraphBuilder::FragShaderData("TAAPixel.hlsl", &m_UB, defines.c_str()));

        pass.SetEnabledFlagPtr(&m_evenFrame);

        passSetups.push_back(pass);
    }

    // odd frames
    {
        GraphBuilder::PassSetup pass(templateData, "taa-apply-odd");
        pass.AddFragColourPassInput("g_currFrameTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        pass.AddFragColourPassInput("g_prevFrameTexture", bufferNames[0]);
        pass.AddFragColourPassInput("g_velocityTexture", "mainScene-velocity");

        pass.AddColourOutput(bufferNames[1]);

        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader(GraphBuilder::FragShaderData("TAAPixel.hlsl", &m_UB, defines.c_str()));

        pass.SetEnabledFlagPtr(&m_oddFrame);

        passSetups.push_back(pass);
    }

    // because we have to have a single result, we add a fake here
    // this conceptually writes to the 'LastEnabled' (ie. either even or odd)
    {
        GraphBuilder::PassSetup pass(templateData, "taa-apply-dummy");
        pass.AddColourOutput(GraphBuilder::PassSetup::AttachmentNameLastEnabled, BlendMode_None, GraphBuilder::LoadOp_Load); // hacky: explicitly pass load even though we don't actually render
        pass.SetRenderCallback(1);
        pass.SetIsResult();
        passSetups.push_back(pass);
    }
    #else
    const char* output_prev = "taa-prev";
    const char* output_pass = "taa-output";

    // first frame only: populate 'other frame'
    {
        GraphBuilder::PassSetup pass(templateData, "taa-init");
        pass.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        pass.AddColourOutput(output_prev, BlendMode_None, GraphBuilder::LoadOp_DontCare);
        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader("CopyPixel.hlsl");
        pass.SetOneShot();
        passSetups.push_back(pass);
    }

    // inputs: 
    // - AttachmentNameSource
    // - previous frame's output before taa
    // outputs: 
    // - blended output
    // - output prior to taa (for next frame)

    {
        GraphBuilder::PassSetup pass(templateData, "taa-apply");
        pass.AddFragColourPassInput("g_currFrameTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        pass.AddFragColourPassInput("g_prevFrameTexture", output_prev);
        pass.AddFragColourPassInput("g_velocityTexture", "mainScene-velocity");

        pass.AddColourOutput(output_pass);

        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader(GraphBuilder::FragShaderData("TAAPixel.hlsl", &m_UB, defines.c_str()));
        pass.SetIsResult();
        passSetups.push_back(pass);
    }

    // copy for next frame (if we could 'swap' textures this wouldn't be necessary)
    {
        GraphBuilder::PassSetup pass(templateData, "taa-copy");
        pass.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        pass.AddColourOutput(output_prev, BlendMode_None, GraphBuilder::LoadOp_DontCare);
        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader("CopyPixel.hlsl");
        passSetups.push_back(pass);
    }
    #endif
}

void TAAGraphNode::Attach(Device* device) 
{ 
    GraphNode::Attach(device);

    m_frame = 0;
}

void TAAGraphNode::Update(const TemplateData& templateData)
{
#ifdef TAA_JITTER
    glm::vec3 offset;

    if (IsEnabled())
    {
        // viewspace is -1 to 1, ie. extent = 2.0f
        float halfPixelX = 1.0f / templateData.m_width;
        float halfPixelY = 1.0f / templateData.m_height;

        halfPixelX *= 0.5f;
        halfPixelY *= 0.5f;

        #ifdef _WINDOWS
        if (GetAsyncKeyState(VK_SHIFT))
            halfPixelX = halfPixelY = 0;
        #endif

        float sign = (m_frame % 2) ? -1.0f : 1.0f;

        offset.x = halfPixelX * sign;
        offset.y = halfPixelY * sign;
        offset.z = 0.0f;
    }
    else
    {
        offset = glm::vec3(0, 0, 0);
    }

    m_view->SetCameraOffset(offset);
#endif

    bool isEven = ((m_frame & 1) == 0);

    m_oddFrame = !isEven;
    m_evenFrame = isEven;

    m_frame++;

    m_UB.m_dirty = true;
}
