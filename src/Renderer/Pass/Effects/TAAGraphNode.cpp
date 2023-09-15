// strictly: this needs scenes with a skybox, or both:
// - SkySphere added in render.cpp
// - WriteVelocityInSkyBox in DeferredSceneRenderPass.cpp

#include "stdafx.h"
#include "Renderer/Pass/Effects/TAAGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "Renderer/View/View.h"

#define TAA_JITTER
#define TAA_BLUR
#define TAA_DOUBLE_BUFFER

#ifdef TAA_DOUBLE_BUFFER
    // roll a copy 'curr to old' into the main shader
    // - this isn't possible without double buffer as we'd have to map the texture read/write
    // - having any copy implies more bandwidth, but otherwise the "last frame buffer" will have the blur in
    // - possibly the copy is avoidable if our input knew it was writing to taa
    #define TAA_ALSO_COPY // i haven't implemented the disabled path as there are already too many variants in here ;P
#endif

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

void InitTAAPass(
    GraphBuilder2::Builder& builder,
    GraphBuilder2::PassSetup& setup,
    const std::string& defines,
    GraphNode::UniformData* ub,
    GraphBuilder2::ResourceHandle hCurrFrame, 
    GraphBuilder2::ResourceHandle hPrevFrame, 
    GraphBuilder2::ResourceHandle hVelocityFrame,
    GraphBuilder2::ResourceHandle hOutFrame
#ifdef TAA_ALSO_COPY
    ,
    GraphBuilder2::ResourceHandle hOutCopyFrame
#endif
)
{
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_currFrameTexture", hCurrFrame, ShaderType_Frag));
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_prevFrameTexture", hPrevFrame, ShaderType_Frag));
    setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_velocityTexture", hVelocityFrame, ShaderType_Frag));

    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutFrame, GraphBuilder::LoadOp_DontCare));
#ifdef TAA_ALSO_COPY
    setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOutCopyFrame, GraphBuilder::LoadOp_DontCare));
#endif

    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader(GraphBuilder::FragShaderData("TAAPixel.hlsl", ub, defines.c_str()));
}

bool TAAGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hSource = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    GraphBuilder2::ResourceHandle hVelocity = builder.FindResourceByName("mainScene-velocity"); // TODO: dehack scene name

    #ifdef TAA_DOUBLE_BUFFER
    GraphBuilder2::ResourceHandle hHistory0 = builder.CreateColourOutput("taa-history0", 1, 1);
    GraphBuilder2::ResourceHandle hHistory1 = builder.CreateColourOutput("taa-history1", 1, 1);
    GraphBuilder2::ResourceHandle hHistoryInit = hHistory1;
    #else
    GraphBuilder2::ResourceHandle hHistory  = builder.CreateColourOutput("taa-prev", 1, 1);
    GraphBuilder2::ResourceHandle hHistoryInit = hHistory;
    #endif

    GraphBuilder2::ResourceHandle hOutput = builder.CreateColourOutput("taa-output", 1, 1);

    // defines
    std::string defines;
    #ifdef TAA_JITTER
    defines.append("TAA_JITTER,");
    #endif
    #ifdef TAA_BLUR
    defines.append("TAA_BLUR,");
    #endif
    #ifdef TAA_ALSO_COPY
    defines.append("TAA_ALSO_COPY,");
    #endif
    if (VelocityU8)
        defines.append("VELOCITY_U8");

    // oneshot init pass
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hHistoryInit, GraphBuilder::LoadOp_DontCare));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        setup.m_oneShot = true;

        builder.AddPass("taa-init", setup);
    }

    #ifdef TAA_DOUBLE_BUFFER
    // even frames
    {
        GraphBuilder2::PassSetup setup(builder);

        InitTAAPass(builder, setup, defines, &m_UB, hSource, hHistory1, hVelocity, hOutput, hHistory0);
        setup.m_enabledFlagPtr = &m_evenFrame;

        builder.AddPass("taa-apply-even", setup);
    }

    // odd frames
    {
        GraphBuilder2::PassSetup setup(builder);

        InitTAAPass(builder, setup, defines, &m_UB, hSource, hHistory0, hVelocity, hOutput, hHistory1);
        setup.m_enabledFlagPtr = &m_oddFrame;

        builder.AddPass("taa-apply-odd", setup);
    }

    // because we have to have a single result, we add a fake here
    // this conceptually writes to the 'LastEnabled' (ie. either even or odd)
    {
        GraphBuilder2::ResourceHandle hLastEnabled = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::LastEnabled);

        GraphBuilder2::PassSetup setup(builder);
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hLastEnabled, GraphBuilder::LoadOp_Load)); // hacky: explicitly pass load even though we don't actually render
        setup.m_isResult = true;
        setup.m_callbackID = 1;

        builder.AddPass("taa-apply-dummy", setup);
    }
    #else
    // inputs: 
    // - AttachmentNameSource
    // - previous frame's output before taa
    // outputs: 
    // - blended output
    // - output prior to taa (for next frame) << we don't actually have this output, but possibly we should
    {
        GraphBuilder2::PassSetup setup(builder);

        InitTAAPass(builder, setup, defines, &m_UB, hSource, hHistory, hVelocity, hOutput);
        setup.m_isResult = true;

        builder.AddPass("taa-apply-dummy", setup);
    }

    // copy SOURCE for next frame
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hHistory, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        builder.AddPass("taa-copy", setup);
    }
    #endif

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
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
#endif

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
