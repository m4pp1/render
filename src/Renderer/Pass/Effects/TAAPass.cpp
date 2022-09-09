// strictly: this needs scenes with a skybox, or both:
// - SkySphere added in render.cpp
// - WriteVelocityInSkyBox in DeferredSceneRenderPass.cpp

#include "stdafx.h"
#include "Renderer/Pass/Effects/TAAPass.h"
#include "Renderer/View/View.h"

#define TAA_JITTER
#define TAA_BLUR
#define TAA_DOUBLE_BUFFER

TAAPass::TAAPass(View* view)
    : Pass("TAA")
    , m_view(view)
    , m_frame(0)
{
    m_CB.m_blurMaxSpeed = 0.02f;
    m_CB.m_jitterMaxDist = 0.005f;
    m_UB.Init("cbEffect", &m_CB, sizeof(m_CB));

    RegisterRangedFloat("PostProc.TAA.BlurMaxDist", m_CB.m_blurMaxSpeed, 0.01f, 0.02f);
    RegisterRangedFloat("PostProc.TAA.JitterMaxDist", m_CB.m_jitterMaxDist, 0.005f, 0.05f);
}

void TAAPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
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
        SubPassSetup subpass(templateData, "taa-init");
        subpass.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddColourOutput(bufferNames[1], BlendMode_None, LoadOp_DontCare);
        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader("CopyPixel.hlsl");
        subpass.SetOneShot();
        subPassSetups.push_back(subpass);
    }

    // even frames
    {
        SubPassSetup subpass(templateData, "taa-apply-even");
        subpass.AddFragColourPassInput("g_currFrameTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddFragColourPassInput("g_prevFrameTexture", bufferNames[1]);
        subpass.AddFragColourPassInput("g_velocityTexture", "mainScene-velocity");

        subpass.AddColourOutput(bufferNames[0]);

        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader(FragShaderData("TAAPixel.hlsl", &m_UB, defines.c_str()));

        subpass.SetEnabledFlagPtr(&m_evenFrame);

        subPassSetups.push_back(subpass);
    }

    // odd frames
    {
        SubPassSetup subpass(templateData, "taa-apply-odd");
        subpass.AddFragColourPassInput("g_currFrameTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddFragColourPassInput("g_prevFrameTexture", bufferNames[0]);
        subpass.AddFragColourPassInput("g_velocityTexture", "mainScene-velocity");

        subpass.AddColourOutput(bufferNames[1]);

        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader(FragShaderData("TAAPixel.hlsl", &m_UB, defines.c_str()));

        subpass.SetEnabledFlagPtr(&m_oddFrame);

        subPassSetups.push_back(subpass);
    }

    // because we have to have a single result, we add a fake here
    // this conceptually writes to the 'LastEnabled' (ie. either even or odd)
    {
        SubPassSetup subpass(templateData, "taa-apply-dummy");
        subpass.AddColourOutput(SubPassSetup::AttachmentNameLastEnabled, BlendMode_None, Pass::LoadOp_Load); // hacky: explicitly pass load even though we don't actually render
        subpass.SetRenderCallback(1);
        subpass.SetIsResult();
        subPassSetups.push_back(subpass);
    }
    #else
    const char* output_prev = "taa-prev";
    const char* output_pass = "taa-output";

    // first frame only: populate 'other frame'
    {
        SubPassSetup subpass(templateData, "taa-init");
        subpass.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddColourOutput(output_prev, BlendMode_None, LoadOp_DontCare);
        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader("CopyPixel.hlsl");
        subpass.SetOneShot();
        subPassSetups.push_back(subpass);
    }

    // inputs: 
    // - AttachmentNameSource
    // - previous frame's output before taa
    // outputs: 
    // - blended output
    // - output prior to taa (for next frame)

    {
        SubPassSetup subpass(templateData, "taa-apply");
        subpass.AddFragColourPassInput("g_currFrameTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddFragColourPassInput("g_prevFrameTexture", output_prev);
        subpass.AddFragColourPassInput("g_velocityTexture", "mainScene-velocity");

        subpass.AddColourOutput(output_pass);

        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader(FragShaderData("TAAPixel.hlsl", &m_UB, defines.c_str()));
        subpass.SetIsResult();
        subPassSetups.push_back(subpass);
    }

    // copy for next frame (if we could 'swap' textures this wouldn't be necessary)
    {
        SubPassSetup subpass(templateData, "taa-copy");
        subpass.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddColourOutput(output_prev, BlendMode_None, LoadOp_DontCare);
        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader("CopyPixel.hlsl");
        subPassSetups.push_back(subpass);
    }
    #endif
}

void TAAPass::Attach(Device* device) 
{ 
    Pass::Attach(device);

    m_frame = 0;
}

void TAAPass::Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions)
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
