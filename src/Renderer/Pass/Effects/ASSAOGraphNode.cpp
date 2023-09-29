// uses intel's ssao shader https://github.com/GameTechDev/ASSAO
// portions you need are in Projects/ASSAO/ASSAO/

#include "stdafx.h"
#include "Renderer/Pass/Effects/ASSAOGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"

constexpr bool DebugWriteIntermediate = false;

#define SSAO_MAX_TAPS                               32
#define SSAO_MAX_REF_TAPS                           512
#define SSAO_ADAPTIVE_TAP_BASE_COUNT                5
#define SSAO_ADAPTIVE_TAP_FLEXIBLE_COUNT            (SSAO_MAX_TAPS-SSAO_ADAPTIVE_TAP_BASE_COUNT)
#define SSAO_DEPTH_MIP_LEVELS                       4

#define SSA_STRINGIZIZER( x )                       SSA_STRINGIZIZER_( x )
#define SSA_STRINGIZIZER_( x )                      #x

ASSAOGraphNode::ASSAOGraphNode(const bool startEnabled)
    : GraphNode("ASSAO")
{
    SetEnabled(startEnabled);

    for(size_t i = 0; i < MaxPasses; ++i)
        m_UB[i].Init("SSAOConstantsBuffer", &m_CB[i], sizeof(m_CB[i]));

    m_settings.QualityLevel = 2; // -1 is lowest quality (don't support '3=adaptive' atm)

    RegisterInt("PostProc.ASSAO.Quality", m_settings.QualityLevel/*, -1, 2*/, Callback_QualityChanged);
    RegisterRangedFloat("PostProc.ASSAO.Radius", m_settings.Radius, 0, 2.0f);
    RegisterRangedFloat("PostProc.ASSAO.ShadowMultiplier", m_settings.ShadowMultiplier, 0, 5.0f);
    RegisterRangedFloat("PostProc.ASSAO.ShadowPower", m_settings.ShadowPower, 0.5f, 5.0f);
    RegisterRangedFloat("PostProc.ASSAO.ShadowClamp", m_settings.ShadowClamp, 0, 1.0f);
    RegisterRangedFloat("PostProc.ASSAO.FadeOutFrom", m_settings.FadeOutFrom, 0, 50.0f);
    RegisterRangedFloat("PostProc.ASSAO.FadeOutTo", m_settings.FadeOutTo, 0, 300.0f);
    // BlurPassCount ignored for now
    RegisterRangedFloat("PostProc.ASSAO.Sharpness", m_settings.Sharpness, 0, 1.0f);
    RegisterRangedFloat("PostProc.ASSAO.TemporalSupersamplingAngleOffset", m_settings.TemporalSupersamplingAngleOffset, 0, (float)M_PI);
    RegisterRangedFloat("PostProc.ASSAO.TemporalSupersamplingRadiusOffset", m_settings.TemporalSupersamplingRadiusOffset, 0, 2.0f);
    RegisterRangedFloat("PostProc.ASSAO.DetailShadowStrength", m_settings.DetailShadowStrength, 0, 5.0f);
}

bool ASSAOGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    int qualityLevel = m_settings.QualityLevel;
    assert(qualityLevel >= -1 && qualityLevel <= 2);

    //

    GraphBuilder2::ResourceHandle hSource = builderParams.GetSource();
    GraphBuilder2::ResourceHandle hDepth  = builderParams.GetDepth();
    GraphBuilder2::ResourceHandle hNormal = builderParams.GetSceneAlias(GraphBuilder2::Scene::Main, GraphBuilder2::SceneOutput::DeferredNormals);

    GraphBuilder2::Scale halfScale = GraphBuilder2::Scale::FromDivisor(2.0f);
    //

    const char* defines =
        "SSAO_MAX_TAPS="                                SSA_STRINGIZIZER(SSAO_MAX_TAPS)                                 ","
        "SSAO_MAX_REF_TAPS="                            SSA_STRINGIZIZER(SSAO_MAX_REF_TAPS)                             ","
        "SSAO_ADAPTIVE_TAP_BASE_COUNT="                 SSA_STRINGIZIZER(SSAO_ADAPTIVE_TAP_BASE_COUNT)                  ","
        "SSAO_ADAPTIVE_TAP_FLEXIBLE_COUNT="             SSA_STRINGIZIZER(SSAO_ADAPTIVE_TAP_FLEXIBLE_COUNT)              ","
        "SSAO_DEPTH_MIP_LEVELS="                        SSA_STRINGIZIZER(SSAO_DEPTH_MIP_LEVELS)                         ","
        "SSAO_ENABLE_NORMAL_WORLD_TO_VIEW_CONVERSION="  SSA_STRINGIZIZER(SSAO_ENABLE_NORMAL_WORLD_TO_VIEW_CONVERSION)   "";

    // samplers (TODO: helper?)

    TextureSamplerSetup pointMirrorSampler; // atm i don't have a wAddressing
    pointMirrorSampler.m_interpolate = false; // point
    pointMirrorSampler.m_uAddressing = TextureSamplerSetup::Addressing_Mirror;
    pointMirrorSampler.m_vAddressing = TextureSamplerSetup::Addressing_Mirror;

    TextureSamplerSetup viewspaceDepthTapSampler;
    viewspaceDepthTapSampler.m_interpolate = false; //point
    viewspaceDepthTapSampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    viewspaceDepthTapSampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

    TextureSamplerSetup linearClampSampler;
    linearClampSampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    linearClampSampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    
    //

    const uint32_t mipLevels = (qualityLevel > 1) ? SSAO_DEPTH_MIP_LEVELS : 1;
    GraphBuilder2::ResourceHandle hHalfDepths[4];
    for (int i = 0; i < 4; ++i)
    {
        char name[256];
        sprintf(name, "assao-halfdepths%d", i + 1);

        hHalfDepths[i] = builder.CreateColourOutput(name, mipLevels, 1, DeviceRenderTargetFormat_R_Float, &halfScale);
    }

    // populate mip zero of each
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_DepthSource", hDepth, ShaderType_Frag, GraphBuilder2::Aspect::Depth)); // added g_depthTexture here and it didn't error on dx. why

        setup.AddOutput(GraphBuilder2::OutputRef(hHalfDepths[0], LoadOp::DontCare));
        if (qualityLevel >= 0)
        {
            setup.AddOutput(GraphBuilder2::OutputRef(hHalfDepths[1], LoadOp::DontCare));
            setup.AddOutput(GraphBuilder2::OutputRef(hHalfDepths[2], LoadOp::DontCare));
        }
        setup.AddOutput(GraphBuilder2::OutputRef(hHalfDepths[3], LoadOp::DontCare));

        #if 0 // retaining as this gives an interesting error implying as they 'inout'. implies you can name inputs
        setup.SetVertShader(Pass::ShaderData("ASSAO.hlsl", nullptr, defines, "VSMain"));
        #else
        setup.SetVertShader("CopyVertex.hlsl");
        #endif
        // we just need the ub for g_ASSAOConsts.DepthUnpackConsts (ie. it's legitimate to pass it)
        GraphBuilder2::ShaderData fragShaderData("ASSAO.hlsl", &m_UB[0], defines, qualityLevel < 0 ? "PSPrepareDepthsHalf" : "PSPrepareDepths");
        fragShaderData.m_shaderModel = ShaderModel::SM_5;
        setup.SetFragShader(fragShaderData);

        builder.AddPass("assao-prepare-depths", setup);
    }

    // populate next mip from previous
    if (qualityLevel > 1)
    {
        const char* sourceNames[4] =
        {
            "g_ViewspaceDepthSource",
            "g_ViewspaceDepthSource1",
            "g_ViewspaceDepthSource2",
            "g_ViewspaceDepthSource3",
        };

        const char* shaderName[4] =
        {
            nullptr,
            "PSPrepareDepthMip1",
            "PSPrepareDepthMip2",
            "PSPrepareDepthMip3",
        };

        for (int i = 1; i < SSAO_DEPTH_MIP_LEVELS; i++)
        {
            GraphBuilder2::PassSetup setup;

            // ok these imply our outputs and inputs need to be able to take mip levels
            // inputs : m_halfDepthsMipViews[0..3][i - 1].SRV
            // outputs: m_halfDepthsMipViews[0..3][i].RTV
            // shader : m_pixelShaderPrepareDepthMip[i - 1] << actually PSPrepareDepthMip[i]

            GraphBuilder2::InputRef inputRef(nullptr, hHalfDepths[0], ShaderType_Frag);
            GraphBuilder2::OutputRef outputRef(hHalfDepths[0], LoadOp::DontCare);
            for (int d = 0; d < 4; d++)
            {
                inputRef.m_hResource = outputRef.m_hResource = hHalfDepths[d];

                inputRef.m_samplerName = sourceNames[d];
                inputRef.m_viewData.m_baseMip = i - 1;

                outputRef.m_viewData.m_baseMip = i;
                //outputRef.m_viewData.m_numMips = mipLevels; << my previous code was a bit ambiguous but this seems like it couldn't be right

                setup.AddInput(inputRef);
                setup.AddOutput(outputRef);
            }

            setup.SetVertShader("CopyVertex.hlsl");
            GraphBuilder2::ShaderData fragShaderData("ASSAO.hlsl", /*nullptr*/&m_UB[0], defines, shaderName[i]);
            fragShaderData.m_shaderModel = ShaderModel::SM_5;
            setup.SetFragShader(fragShaderData);

            char passName[256];
            sprintf(passName, "assao-depth-mips-%d", i);
            builder.AddPass(passName, setup);
        }
    }

    // numLayers seems to vary in my original impl, but i'm going with the larger value; 4 (that's also what passIndex loops over)
    GraphBuilder2::ResourceHandle hFinal = builder.CreateColourOutput("assao-final", 1, 4, DeviceRenderTargetFormat_RG_U8_Linear, &halfScale);
    GraphBuilder2::ResourceHandle hPing  = builder.CreateColourOutput("assao-ping",  1, 1, DeviceRenderTargetFormat_RG_U8_Linear, &halfScale); // only has 1
    GraphBuilder2::ResourceHandle hPong  = builder.CreateColourOutput("assao-pong",  1, 1, DeviceRenderTargetFormat_RG_U8_Linear, &halfScale); // 

    for (int passIndex = 0; passIndex < 4; ++passIndex)
    {
        char passName[256];

        if ((qualityLevel < 0) && ((passIndex == 1 || passIndex == 2)))
        {
            // fudge: we can skip these passes, but writing something to keep SubPass from grumping
            // since we only write to layer 0 and 2 that means layers 1 and 2 don't have consistent 'isFirstReference'.
            // as a workaround i have this dummy pass which writes /something/ there
            GraphBuilder2::PassSetup setup;

            GraphBuilder2::OutputRef outputRef(hFinal, LoadOp::DontCare);
            outputRef.m_viewData.m_baseLayer = passIndex;

            setup.SetVertShader("CopyVertex.hlsl");
            setup.SetFragShader(GraphBuilder2::ShaderData("WritePixel.hlsl"));

            sprintf(passName, "assao-pass-%d-fudge", passIndex);
            builder.AddPass(passName, setup);
            continue;
        }

        int blurPasses = m_settings.BlurPassCount;
        if (qualityLevel < 0)
            blurPasses = std::min(blurPasses, 1);

        // generate
        {
            GraphBuilder2::PassSetup setup;

            // added g_depthTexture here and it didn't error on dx. why
            // ok, i /will/ use normals, but largely because i can't uav output from previous pass
            GraphBuilder2::InputRef halfDepths("g_ViewspaceDepthSource", hHalfDepths[passIndex], ShaderType_Frag);
            halfDepths.m_viewData.m_baseMip = GraphBuilder2::ViewData::AllMips;
            setup.AddInput(halfDepths);
            setup.AddInput(GraphBuilder2::InputRef("g_NormalmapSource", hNormal, ShaderType_Frag));

            setup.m_customSamplerSetups.push_back(MaterialSetup::CustomSamplerSetup("g_PointMirrorSampler", ShaderType_Frag, pointMirrorSampler, false));
            setup.m_customSamplerSetups.push_back(MaterialSetup::CustomSamplerSetup("g_ViewspaceDepthTapSampler", ShaderType_Frag, viewspaceDepthTapSampler, false));

            // can be r16_float, but we don't have that atm
            // note: currently we only use the first mip level, making space for later
            // RG8_UNORM would be fine
            GraphBuilder2::ResourceHandle hOutput = (blurPasses == 0) ? hFinal    : hPing;
            uint32_t numLayers                    = (blurPasses == 0) ? 4         : 1;      // TODO: shouldn't this be ?1:4
            uint32_t layerIndex                   = (blurPasses == 0) ? passIndex : 0;

            GraphBuilder2::OutputRef outputRef(hOutput, LoadOp::DontCare);
            //outputRef.m_viewData.m_numLayers = numLayers; again, i'm assuming this shouldn't be here (or we'd overwrite)
            outputRef.m_viewData.m_baseLayer = layerIndex;
            setup.AddOutput(outputRef);

            const char* generateShaderNames[5] =
            {
                "PSGenerateQ0",
                "PSGenerateQ1",
                "PSGenerateQ2",
                "PSGenerateQ3",
                "PSGenerateQ3Base",
            };
            int generateShaderIndex = std::max(qualityLevel, 0);
            const char* generateShaderName = generateShaderNames[generateShaderIndex];
            // TODO: i passed a null uniformData here and there was no warning about buffer size reflection mismatch on bind,
            // nor about the buffer being missing when set to 9 in the hlsl
            setup.SetVertShader("CopyVertex.hlsl");
            GraphBuilder2::ShaderData fragShaderData("ASSAO.hlsl", &m_UB[passIndex], defines, generateShaderName);
            fragShaderData.m_shaderModel = ShaderModel::SM_5;
            setup.SetFragShader(fragShaderData);

            sprintf(passName, "assao-pass-%d-generate", passIndex);
            builder.AddPass(passName, setup);
        }

        // blur
        if (blurPasses > 0)
        {
            int wideBlursRemaining = std::max(0, blurPasses - 2);

            for (int i = 0; i < blurPasses; ++i)
            {
                GraphBuilder2::PassSetup setup;

                setup.AddInput(GraphBuilder2::InputRef("g_BlurInput", hPing, ShaderType_Frag));

                setup.m_customSamplerSetups.push_back(MaterialSetup::CustomSamplerSetup("g_LinearClampSampler", ShaderType_Frag, linearClampSampler, false)); // pretty sure this is the default, but setting to be sure
                setup.m_customSamplerSetups.push_back(MaterialSetup::CustomSamplerSetup("g_PointMirrorSampler", ShaderType_Frag, pointMirrorSampler, false));

                // as per pingPongHalfResultsB, format could be better
                GraphBuilder2::ResourceHandle hOutput = (i == (blurPasses - 1)) ? hFinal    : hPong;
                uint32_t numLayers                    = (i == (blurPasses - 1)) ? 4         : 1;
                uint32_t layerIndex                   = (i == (blurPasses - 1)) ? passIndex : 0;

                GraphBuilder2::OutputRef outputRef(hOutput, LoadOp::DontCare);
                //outputRef.m_viewData.m_numLayers = numLayers; again, i'm assuming this shouldn't be here
                outputRef.m_viewData.m_baseLayer = layerIndex;
                setup.AddOutput(outputRef);

                const char* blurShaderName;
                if (qualityLevel > 0)
                {
                    if (wideBlursRemaining > 0)
                    {
                        blurShaderName = "PSSmartBlurWide";
                        wideBlursRemaining--;
                    }
                    else
                        blurShaderName = "PSSmartBlur";
                }
                else
                    blurShaderName = "PSNonSmartBlur";

                setup.SetVertShader("CopyVertex.hlsl");
                GraphBuilder2::ShaderData fragShaderData("ASSAO.hlsl", &m_UB[passIndex], defines, blurShaderName);
                fragShaderData.m_shaderModel = ShaderModel::SM_5;
                setup.SetFragShader(fragShaderData);

                sprintf(passName, "assao-pass-%d-blur-%d", passIndex, i);
                builder.AddPass(passName, setup);

                std::swap(hPing, hPong);
            }
        }
    }

    // helper
    struct AddDepth
    {
        static void Go(GraphBuilder2::PassSetup& setup, GraphBuilder2::ResourceHandle hDepth)
        {
            // looks a bit severe on the skybox, so add stencil test
            setup.AddOutput(GraphBuilder2::OutputRef(hDepth, LoadOp::Load));
            setup.m_depthStencil.m_depthWrite = false; // tbh it's kinda weird that is the default in postproc. i guess it makes sense for callback passes
            setup.m_depthStencil.m_stencilPassIfSet = true;
        }
    };

    // optionally create an intermediate
    GraphBuilder2::ResourceHandle hSSAOTarget = hSource;
    LoadOp applyLoadOp = LoadOp::Load;
    BlendMode applyBlend = BlendMode_Multiply; // blend with original pass input

    if (DebugWriteIntermediate)
    {
        // we can reduce the resolution on this, but the original paper suggests 'apply' should be run full-resolution
        hSSAOTarget = builder.CreateColourOutput("ssao-temp", 1, 1, DeviceRenderTargetFormat_R_Float/*, &halfScale*/);

        applyLoadOp = LoadOp::Clear;
        applyBlend = BlendMode_None;
    }

    // apply: to source, as a multiply
    {
        GraphBuilder2::PassSetup setup;

        GraphBuilder2::InputRef inputRef("g_FinalSSAO", hFinal, ShaderType_Frag);
        inputRef.m_viewData.m_baseLayer = GraphBuilder2::ViewData::AllMips;
        inputRef.m_viewData.m_baseMip = GraphBuilder2::ViewData::AllLayers;
        setup.AddInput(inputRef);

        setup.m_customSamplerSetups.push_back(MaterialSetup::CustomSamplerSetup("g_LinearClampSampler", ShaderType_Frag, linearClampSampler, false)); // pretty sure this is the default, but setting to be sure

        setup.AddOutput(GraphBuilder2::OutputRef(hSSAOTarget, applyLoadOp, applyBlend)); 

        if (DebugWriteIntermediate == false) // possibly we could do this uncontionally, if this becomes a non-debug feature
            AddDepth::Go(setup, hDepth);

        const char* applyShaderName;
        GraphNode::UniformData* ub = nullptr;
        if (qualityLevel < 0)
            applyShaderName = "PSNonSmartHalfApply";
        else if (qualityLevel == 0)
            applyShaderName = "PSNonSmartApply";
        else
        {
            // cbuffer access seems to be HalfViewportPixelSize and InvSharpness, which look constant accross the passes
            applyShaderName = "PSApply";
            ub = &m_UB[0];
        }

        setup.SetVertShader("CopyVertex.hlsl");
        GraphBuilder2::ShaderData fragShaderData("ASSAO.hlsl", ub, defines, applyShaderName);
        fragShaderData.m_shaderModel = ShaderModel::SM_5;
        setup.SetFragShader(fragShaderData);
        
        if (DebugWriteIntermediate == false)
            setup.m_isResult = true;

        builder.AddPass(DebugWriteIntermediate ? "assao-temp": "assao-apply", setup);
    }

    // if we're using an intermediate, apply it
    if (DebugWriteIntermediate)
    {
        GraphBuilder2::PassSetup setup;

        setup.AddInput(GraphBuilder2::InputRef("g_colourTexture", hSSAOTarget, ShaderType::ShaderType_Frag));

        setup.AddOutput(GraphBuilder2::OutputRef(hSource, LoadOp::Load, BlendMode_Multiply));
        AddDepth::Go(setup, hDepth);

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(GraphBuilder2::ShaderData("CopyPixel.hlsl", nullptr, "COPY_RRR"));
        setup.m_isResult = true;
        builder.AddPass("assao-apply", setup);
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
// DeviceRenderTargetFormat_DefaultMonoTarget instead? doesn't explicitly specify if it's 8bit/float though
void ASSAOGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    unsigned int halfW  = templateData.m_width / 2;
    unsigned int halfH = templateData.m_height / 2;

    int qualityLevel = m_settings.QualityLevel;
    assert(qualityLevel >= -1 && qualityLevel <= 2);

    const char* halfDepths[4] =
    {
        "halfdepths1",
        "halfdepths2",
        "halfdepths3",
        "halfdepths4",
    };

    const char* defines =
        "SSAO_MAX_TAPS="                                SSA_STRINGIZIZER(SSAO_MAX_TAPS)                                 ","
        "SSAO_MAX_REF_TAPS="                            SSA_STRINGIZIZER(SSAO_MAX_REF_TAPS)                             ","
        "SSAO_ADAPTIVE_TAP_BASE_COUNT="                 SSA_STRINGIZIZER(SSAO_ADAPTIVE_TAP_BASE_COUNT)                  ","
        "SSAO_ADAPTIVE_TAP_FLEXIBLE_COUNT="             SSA_STRINGIZIZER(SSAO_ADAPTIVE_TAP_FLEXIBLE_COUNT)              ","
        "SSAO_DEPTH_MIP_LEVELS="                        SSA_STRINGIZIZER(SSAO_DEPTH_MIP_LEVELS)                         ","
        "SSAO_ENABLE_NORMAL_WORLD_TO_VIEW_CONVERSION="  SSA_STRINGIZIZER(SSAO_ENABLE_NORMAL_WORLD_TO_VIEW_CONVERSION)   "";

    TextureSamplerSetup pointMirrorSampler;
    pointMirrorSampler.m_interpolate = false; // point
    pointMirrorSampler.m_uAddressing = TextureSamplerSetup::Addressing_Mirror;
    pointMirrorSampler.m_vAddressing = TextureSamplerSetup::Addressing_Mirror;
    // atm i don't have a wAddressing

    TextureSamplerSetup viewspaceDepthTapSampler;
    viewspaceDepthTapSampler.m_interpolate = false; //point
    viewspaceDepthTapSampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    viewspaceDepthTapSampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

    TextureSamplerSetup linearClampSampler;
    linearClampSampler.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    linearClampSampler.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;

    const uint32_t mipLevels = (qualityLevel > 1) ? SSAO_DEPTH_MIP_LEVELS : 1;
    {
        GraphBuilder::PassSetup pass(templateData, "assao-prepare-depths");

        // added g_depthTexture here and it didn't error on dx. why
        pass.AddFragDepthPassInput("g_DepthSource", GraphBuilder::PassSetup::AttachmentNameDepth);
        pass.AddColourOutput(halfDepths[0], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);
        if (qualityLevel >= 0)
        {
            pass.AddColourOutput(halfDepths[1], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);
            pass.AddColourOutput(halfDepths[2], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);
        }
        pass.AddColourOutput(halfDepths[3], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);

        #if 0 // retaining as this gives an interesting error implying as they 'inout'. implies you can name inputs
        pass.SetVertShader(Pass::ShaderData("ASSAO.hlsl", nullptr, defines, "VSMain"));
        #else
        pass.SetVertShader("CopyVertex.hlsl");
        #endif
        // we just need the ub for g_ASSAOConsts.DepthUnpackConsts (ie. it's legitimate to pass it)
        pass.SetFragShader(GraphBuilder::FragShaderData("ASSAO.hlsl", &m_UB[0], defines, qualityLevel < 0 ? "PSPrepareDepthsHalf" : "PSPrepareDepths", ShaderModel::SM_5));

        pass.SetSize(halfW, halfH);

        passSetups.push_back(pass);
    }

    if (qualityLevel > 1)
    {
        //GraphBuilder::PassSetup subpass(templateData, "assao-depth-mips");

        const char* sourceNames[4] =
        {
            "g_ViewspaceDepthSource",
            "g_ViewspaceDepthSource1",
            "g_ViewspaceDepthSource2",
            "g_ViewspaceDepthSource3",
        };

        const char* shaderName[4] = 
        {
            nullptr,
            "PSPrepareDepthMip1",
            "PSPrepareDepthMip2",
            "PSPrepareDepthMip3",
        };

        for (int i = 1; i < SSAO_DEPTH_MIP_LEVELS; i++)
        {
            char passName[256];
            sprintf(passName, "assao-depth-mips-%d", i);

            GraphBuilder::PassSetup pass(templateData, passName);

            // ok these imply our outputs and inputs need to be able to take mip levels
            // outputs: m_halfDepthsMipViews[0..3][i].RTV
            // inputs : m_halfDepthsMipViews[0..3][i - 1].SRV
            // shader : m_pixelShaderPrepareDepthMip[i - 1] << actually PSPrepareDepthMip[i]

            pass.AddColourOutput(halfDepths[0], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);
            pass.AddColourOutput(halfDepths[1], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);
            pass.AddColourOutput(halfDepths[2], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);
            pass.AddColourOutput(halfDepths[3], BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);

            pass.AddFragColourPassInput(sourceNames[0], halfDepths[0], i - 1, 0);
            pass.AddFragColourPassInput(sourceNames[1], halfDepths[1], i - 1, 0);
            pass.AddFragColourPassInput(sourceNames[2], halfDepths[2], i - 1, 0);
            pass.AddFragColourPassInput(sourceNames[3], halfDepths[3], i - 1, 0);

            pass.SetVertShader("CopyVertex.hlsl");
            pass.SetFragShader(GraphBuilder::FragShaderData("ASSAO.hlsl", /*nullptr*/&m_UB[0], defines, shaderName[i], ShaderModel::SM_5));

            passSetups.push_back(pass);
        }
    }

    const char* finalRT = "g_FinalSSAO";
    for (int passIndex = 0; passIndex < 4; ++passIndex)
    {
        char passName[256];

        if ((qualityLevel < 0) && ((passIndex == 1 || passIndex == 2)))
        {
            // fudge: we can skip these passes, but writing something to keep SubPass from grumping
            // since we only write to layer 0 and 2 that means layers 1 and 2 don't have consistent 'isFirstReference'
            // as a workaround i have this dummy pass which writes /something/ there
            sprintf(passName, "assao-pass-%d-fudge", passIndex);

            GraphBuilder::PassSetup pass(templateData, passName);
            pass.AddColourOutput(finalRT, BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_RG_U8_Linear, nullptr, 1, 0, 1, passIndex);

            pass.SetVertShader("CopyVertex.hlsl");
            pass.SetFragShader(GraphBuilder::FragShaderData("WritePixel.hlsl"));
            pass.SetSize(halfW, halfH);

            passSetups.push_back(pass);
            continue;
        }

        int blurPasses = m_settings.BlurPassCount;
        if (qualityLevel < 0)
            blurPasses = std::min(blurPasses, 1);

        const char* pingRT = "pingPongHalfResultsA";
        const char* pongRT = "pingPongHalfResultsB";

        // generate
        {
            sprintf(passName, "assao-pass-%d-generate", passIndex);
            GraphBuilder::PassSetup pass(templateData, passName);

            // added g_depthTexture here and it didn't error on dx. why
            // ok, i /will/ use normals, but largely because i can't uav output from previous pass
            pass.AddFragColourPassInput("g_ViewspaceDepthSource", halfDepths[passIndex]);
            pass.AddFragColourPassInput("g_NormalmapSource", "mainScene-normal");

            pass.AddFragCustomSampler("g_PointMirrorSampler", pointMirrorSampler);
            pass.AddFragCustomSampler("g_ViewspaceDepthTapSampler", viewspaceDepthTapSampler);

            // can be r16_float, but we don't have that atm
            // note: currently we only use the first mip level, making space for later
            // RG8_UNORM would be fine
            const char* output  = (blurPasses == 0) ? finalRT  : pingRT;
            uint32_t numLayers  = (blurPasses == 0) ? 4        : 1;      // TODO: shouldn't this be ?1:4
            uint32_t layerIndex = (blurPasses == 0) ? passIndex: 0;

            pass.AddColourOutput(output, BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_RG_U8_Linear, nullptr, 1, 0, numLayers, layerIndex);

            const char* generateShaderNames[5] =
            {
                "PSGenerateQ0",
                "PSGenerateQ1",
                "PSGenerateQ2",
                "PSGenerateQ3",
                "PSGenerateQ3Base",
            };
            int generateShaderIndex = std::max(qualityLevel, 0);
            const char* generateShaderName = generateShaderNames[generateShaderIndex];

            // TODO: i passed a null uniformData here and there was no warning about buffer size reflection mismatch on bind,
            // nor about the buffer being missing when set to 9 in the hlsl
            pass.SetVertShader("CopyVertex.hlsl");
            pass.SetFragShader(GraphBuilder::FragShaderData("ASSAO.hlsl", &m_UB[passIndex], defines, generateShaderName, ShaderModel::SM_5));

            pass.SetSize(halfW, halfH);

            passSetups.push_back(pass);
        }

        // blur
        if (blurPasses > 0)
        {
            int wideBlursRemaining = std::max(0, blurPasses - 2);

            for (int i = 0; i < blurPasses; ++i)
            {
                sprintf(passName, "assao-pass-%d-blur-%d", passIndex, i);
                GraphBuilder::PassSetup pass(templateData, passName);

                #if 0
                pass.AddFragColourPassInput("g_BlurInput", "pingPongHalfResultsA", 0/*, pass << we only have 1 layer, don't use pass */);
                #else // afaics bugfix: we weren't alternating the input
                pass.AddFragColourPassInput("g_BlurInput", pingRT, 0/*, pass << we only have 1 layer, don't use pass */);
                #endif
                pass.AddFragCustomSampler("g_LinearClampSampler", linearClampSampler); // pretty sure this is the default, but setting to be sure
                pass.AddFragCustomSampler("g_PointMirrorSampler", pointMirrorSampler);

                // as per pingPongHalfResultsB, format could be better
                const char* output  = (i == (blurPasses-1)) ? finalRT  : pongRT;
                uint32_t numLayers  = (i == (blurPasses-1)) ? 4        : 1;
                uint32_t layerIndex = (i == (blurPasses-1)) ? passIndex: 0;
                pass.AddColourOutput(output, BlendMode_None, LoadOp::DontCare, DeviceRenderTargetFormat_RG_U8_Linear, nullptr, 1, 0, numLayers, layerIndex);

                const char* blurShaderName;
                if (qualityLevel > 0)
                {
                    if (wideBlursRemaining > 0)
                    {
                        blurShaderName = "PSSmartBlurWide";
                        wideBlursRemaining--;
                    }
                    else
                        blurShaderName = "PSSmartBlur";
                }
                else
                    blurShaderName = "PSNonSmartBlur";

                pass.SetVertShader("CopyVertex.hlsl");
                pass.SetFragShader(GraphBuilder::FragShaderData("ASSAO.hlsl", &m_UB[passIndex], defines, blurShaderName, ShaderModel::SM_5));

                pass.SetSize(halfW, halfH);

                passSetups.push_back(pass);

                std::swap(pingRT, pongRT);
            }
        }
    }

#if 0
    // apply: to something only visible in rdoc which can't mess up output
    {
        PassSetup pass(templateData, "assao-non-smart-half-apply");

        pass.AddFragColourPassInput("g_FinalSSAO", "final");
        pass.AddFragCustomSampler("g_LinearClampSampler", linearClampSampler); // pretty sure this is the default, but setting to be sure

        pass.AddColourOutput("assao-out", BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_ARGB_U8);

        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader(Pass::ShaderData("ASSAO.hlsl", nullptr, defines, "PSNonSmartHalfApply", "ps_5_0"));

        pass.SetSize(halfW, halfH);

        subPassSetups.push_back(pass);
    }

    // add a dummy copy otherwise it'll use a reduced output in the next pass (we don't actually have an output)
    {
        PassSetup pass(templateData, "assao-dummy-copy");

        pass.AddFragColourPassInput("g_colourTexture", PassSetup::AttachmentNameSource);
        pass.AddColourOutput("dummy-out");

        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader("CopyPixel.hlsl");

        pass.SetIsResult();
        subPassSetups.push_back(pass);
    }
#else
    // apply: to source, as a multiply
    {
        GraphBuilder::PassSetup pass(templateData, "assao-apply");

        pass.AddFragColourPassInput("g_FinalSSAO", finalRT, GraphBuilder2::ViewData::AllMips, GraphBuilder2::ViewData::AllLayers); // expects Texture2DArray, so give all slices
        pass.AddFragCustomSampler("g_LinearClampSampler", linearClampSampler); // pretty sure this is the default, but setting to be sure

        pass.AddColourOutput(GraphBuilder::PassSetup::AttachmentNameSource, BlendMode_Multiply, LoadOp::Load); // blend with original pass input
        
        #if 1 // looks a bit severe on the skybox, so add stencil test
        pass.AddDepthOutput(GraphBuilder::PassSetup::AttachmentNameDepth);
        pass.SetDepthWrite(false); // tbh it's kinda weird that is the default in postproc. i guess it makes sense for callback passes
        pass.SetStencilTest(GraphBuilder::StencilTest_IfSet);
        #endif

        const char* applyShaderName;
        GraphNode::UniformData* ub = nullptr;
        if (qualityLevel < 0)
            applyShaderName = "PSNonSmartHalfApply";
        else if (qualityLevel == 0)
            applyShaderName = "PSNonSmartApply";
        else
        {
            // cbuffer access seems to be HalfViewportPixelSize and InvSharpness, which look constant accross the passes
            applyShaderName = "PSApply";
            ub = &m_UB[0];
        }

        pass.SetVertShader("CopyVertex.hlsl");
        pass.SetFragShader(GraphBuilder::FragShaderData("ASSAO.hlsl", ub, defines, applyShaderName, ShaderModel::SM_5));

        pass.SetIsResult();

        passSetups.push_back(pass);
    }
#endif
}
#endif

float Clamp(const float val, const float min, const float max)
{
    return std::min(std::max(val, min), max);
}

void ASSAOGraphNode::Update(const TemplateData& templateData)
{
    Camera* camera = Device::Get()->GetCamera();

    if (camera) // null on Attach()
    {
        for(int i = 0; i < 4; ++i)
            UpdateConstants(templateData, camera, i, m_CB[i], m_UB[i]);
    }
}

void ASSAOGraphNode::UpdateConstants(const TemplateData& templateData, class Camera* camera, const int pass, ASSAOConstants& constants, UniformData& uniformData)
{
    // replaces 'inputs'
    bool MatricesRowMajorOrder = true;  // their samples default to this
    bool generateNormals = true;        // we don't need to, but works consistently in forward and deferred if we do
    float NormalsUnpackMul =  2.0f;     // normals are packed in argb8
    float NormalsUnpackAdd = -1.0f;

    const glm::matrix& proj = camera->GetProjMatrix();

    float halfWidth      = (float)templateData.m_width  / 2.0f;
    float halfHeight     = (float)templateData.m_height / 2.0f;
    float quarterWidth   = (float)templateData.m_width  / 4.0f;
    float quarterHeight  = (float)templateData.m_height / 4.0f;

    // adapted from ASSAODX11::UpdateConstants()
    constants.ViewportPixelSize     = glm::vec2(1.0f / (float)templateData.m_width, 1.0f / (float)templateData.m_height);
    constants.HalfViewportPixelSize = glm::vec2(1.0f / (float)halfWidth,            1.0f / (float)halfHeight);

    constants.Viewport2xPixelSize        = glm::vec2(constants.ViewportPixelSize.x   * 2.0f,  constants.ViewportPixelSize.y   * 2.0f );
    constants.Viewport2xPixelSize_x_025  = glm::vec2(constants.Viewport2xPixelSize.x * 0.25f, constants.Viewport2xPixelSize.y * 0.25f);

    float depthLinearizeMul = (MatricesRowMajorOrder) ? (-proj[3].z) : (-proj[2].z);           // float depthLinearizeMul = ( clipFar * clipNear ) / ( clipFar - clipNear );
    float depthLinearizeAdd = (MatricesRowMajorOrder) ? ( proj[2].z) : ( proj[2].z);           // float depthLinearizeAdd = clipFar / ( clipFar - clipNear );
    // correct the handedness issue. need to make sure this below is correct, but I think it is.
    if (depthLinearizeMul * depthLinearizeAdd < 0)
        depthLinearizeAdd = -depthLinearizeAdd;
    constants.DepthUnpackConsts = glm::vec2(depthLinearizeMul, depthLinearizeAdd);

    float tanHalfFOVY = 1.0f / proj[1].y;    // = tanf( drawContext.Camera.GetYFOV( ) * 0.5f );
    float tanHalfFOVX = 1.0F / proj[0].x;    // = tanHalfFOVY * drawContext.Camera.GetAspect( );
    constants.CameraTanHalfFOV = glm::vec2(tanHalfFOVX, tanHalfFOVY);

    constants.NDCToViewMul = glm::vec2(constants.CameraTanHalfFOV.x * 2.0f, constants.CameraTanHalfFOV.y * -2.0f);
    constants.NDCToViewAdd = glm::vec2(constants.CameraTanHalfFOV.x * -1.0f, constants.CameraTanHalfFOV.y * 1.0f);

    constants.EffectRadius = Clamp(m_settings.Radius, 0.0f, 100000.0f);
    constants.EffectShadowStrength = Clamp(m_settings.ShadowMultiplier * 4.3f, 0.0f, 10.0f);
    constants.EffectShadowPow = Clamp(m_settings.ShadowPower, 0.0f, 10.0f);
    constants.EffectShadowClamp = Clamp(m_settings.ShadowClamp, 0.0f, 1.0f);
    constants.EffectFadeOutMul = -1.0f / (m_settings.FadeOutTo - m_settings.FadeOutFrom);
    constants.EffectFadeOutAdd = m_settings.FadeOutFrom / (m_settings.FadeOutTo - m_settings.FadeOutFrom) + 1.0f;
    constants.EffectHorizonAngleThreshold = Clamp(m_settings.HorizonAngleThreshold, 0.0f, 1.0f);

    // 1.2 seems to be around the best trade off - 1.0 means on-screen radius will stop/slow growing when the camera is at 1.0 distance, so, depending on FOV, basically filling up most of the screen
    // This setting is viewspace-dependent and not screen size dependent intentionally, so that when you change FOV the effect stays (relatively) similar.
    float effectSamplingRadiusNearLimit = (m_settings.Radius * 1.2f);

    // if the depth precision is switched to 32bit float, this can be set to something closer to 1 (0.9999 is fine)
    constants.DepthPrecisionOffsetMod = 0.9992f;

    // consts.RadiusDistanceScalingFunctionPow     = 1.0f - Clamp( settings.RadiusDistanceScalingFunction, 0.0f, 1.0f );

#if 0
    int lastHalfDepthMipX = m_halfDepthsMipViews[0][SSAO_DEPTH_MIP_LEVELS - 1].Size.x;
    int lastHalfDepthMipY = m_halfDepthsMipViews[0][SSAO_DEPTH_MIP_LEVELS - 1].Size.y;
#else
    // this isn't actually used
    //int lastHalfDepthMipX = halfWidth  >> (SSAO_DEPTH_MIP_LEVELS - 1);
    //int lastHalfDepthMipY = halfHeight >> (SSAO_DEPTH_MIP_LEVELS - 1);
#endif

    // used to get average load per pixel; 9.0 is there to compensate for only doing every 9th InterlockedAdd in PSPostprocessImportanceMapB for performance reasons
    constants.LoadCounterAvgDiv = 9.0f / (float)(quarterWidth * quarterHeight * 255.0);

    // Special settings for lowest quality level - just nerf the effect a tiny bit
    if (m_settings.QualityLevel <= 0)
    {
        //consts.EffectShadowStrength     *= 0.9f;
        effectSamplingRadiusNearLimit *= 1.50f;

        if (m_settings.QualityLevel < 0)
            constants.EffectRadius *= 0.8f;
    }
    effectSamplingRadiusNearLimit /= tanHalfFOVY; // to keep the effect same regardless of FOV

    constants.EffectSamplingRadiusNearLimitRec = 1.0f / effectSamplingRadiusNearLimit;

    constants.AdaptiveSampleCountLimit = m_settings.AdaptiveQualityLimit;

    constants.NegRecEffectRadius = -1.0f / constants.EffectRadius;

    constants.PerPassFullResCoordOffset = glm::int2(pass % 2, pass / 2);
    constants.PerPassFullResUVOffset = glm::vec2(((pass % 2) - 0.0f) / templateData.m_width, ((pass / 2) - 0.0f) / templateData.m_height);

    constants.InvSharpness = Clamp(1.0f - m_settings.Sharpness, 0.0f, 1.0f);
    constants.PassIndex = pass;
    constants.QuarterResPixelSize = glm::vec2(1.0f / (float)quarterWidth, 1.0f / (float)quarterHeight);

    float additionalAngleOffset = m_settings.TemporalSupersamplingAngleOffset;  // if using temporal supersampling approach (like "Progressive Rendering Using Multi-frame Sampling" from GPU Pro 7, etc.)
    float additionalRadiusScale = m_settings.TemporalSupersamplingRadiusOffset; // if using temporal supersampling approach (like "Progressive Rendering Using Multi-frame Sampling" from GPU Pro 7, etc.)
    const int subPassCount = 5;
    for (int subPass = 0; subPass < subPassCount; subPass++)
    {
        int a = pass;
        int b = subPass;

        int spmap[5]{ 0, 1, 4, 3, 2 };
        b = spmap[subPass];

        float ca, sa;
        float angle0 = ((float)a + (float)b / (float)subPassCount) * (3.1415926535897932384626433832795f) * 0.5f;
        angle0 += additionalAngleOffset;

        ca = ::cosf(angle0);
        sa = ::sinf(angle0);

        float scale = 1.0f + (a - 1.5f + (b - (subPassCount - 1.0f) * 0.5f) / (float)subPassCount) * 0.07f;
        scale *= additionalRadiusScale;

        constants.PatternRotScaleMatrices[subPass] = glm::vec4(scale * ca, scale * -sa, -scale * sa, -scale * ca);
    }

    if (!generateNormals)
    {
        constants.NormalsUnpackMul = NormalsUnpackMul;
        constants.NormalsUnpackAdd = NormalsUnpackAdd;
    }
    else
    {
        constants.NormalsUnpackMul = 2.0f;
        constants.NormalsUnpackAdd = -1.0f;
    }
    constants.DetailAOStrength = m_settings.DetailShadowStrength;
    constants.Dummy0 = 0.0f;

#if SSAO_ENABLE_NORMAL_WORLD_TO_VIEW_CONVERSION
    if (!generateNormals)
    {
        constants.NormalsWorldToViewspaceMatrix = inputs->NormalsWorldToViewspaceMatrix;
        if (!inputs->MatricesRowMajorOrder)
            constants.NormalsWorldToViewspaceMatrix.Transpose();
    }
    else
    {
        constants.NormalsWorldToViewspaceMatrix.SetIdentity();
    }
#endif

    uniformData.m_dirty = true;
}

void ASSAOGraphNode::TweakEventRaised(int id)
{
    if (id == Callback_QualityChanged)
    {
        m_settings.QualityLevel = std::max(m_settings.QualityLevel, -1);
        m_settings.QualityLevel = std::min(m_settings.QualityLevel, 2);

        static bool firstTimeBodge = true;
        if (firstTimeBodge)
        {
            // TODO: fix tweak, it erroneously generates an event during startup
            firstTimeBodge = false;
        }
        else
        {
            // cheekily trigger full Graph update
            id = Callback_BaseToggled;
        }
    }

    return GraphNode::TweakEventRaised(id);
}
