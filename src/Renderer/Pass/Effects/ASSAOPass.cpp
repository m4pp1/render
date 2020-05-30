// uses intel's ssao shader https://github.com/GameTechDev/ASSAO
// portions you need are in Projects/ASSAO/ASSAO/

#include "stdafx.h"
#include "Renderer/Pass/Effects/ASSAOPass.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"

#define SSAO_MAX_TAPS                               32
#define SSAO_MAX_REF_TAPS                           512
#define SSAO_ADAPTIVE_TAP_BASE_COUNT                5
#define SSAO_ADAPTIVE_TAP_FLEXIBLE_COUNT            (SSAO_MAX_TAPS-SSAO_ADAPTIVE_TAP_BASE_COUNT)
#define SSAO_DEPTH_MIP_LEVELS                       4

#define SSA_STRINGIZIZER( x )                       SSA_STRINGIZIZER_( x )
#define SSA_STRINGIZIZER_( x )                      #x

ASSAOPass::ASSAOPass(const bool startEnabled)
    : Pass("ASSAO")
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

// DeviceRenderTargetFormat_DefaultMonoTarget instead? doesn't explicitly specify if it's 8bit/float though
void ASSAOPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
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
        SubPassSetup subpass(templateData, "assao-prepare-depths");

        // added g_depthTexture here and it didn't error on dx. why
        subpass.AddFragDepthPassInput("g_DepthSource", SubPassSetup::AttachmentNameDepth); 
        subpass.AddColourOutput(halfDepths[0], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);
        if (qualityLevel >= 0)
        {
            subpass.AddColourOutput(halfDepths[1], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);
            subpass.AddColourOutput(halfDepths[2], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);
        }
        subpass.AddColourOutput(halfDepths[3], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels);

        #if 0 // retaining as this gives an interesting error implying as they 'inout'. implies you can name inputs
        subpass.SetVertShader(Pass::ShaderData("ASSAO.hlsl", nullptr, defines, "VSMain"));
        #else
        subpass.SetVertShader("CopyVertex.hlsl");
        #endif
        // we just need the ub for g_ASSAOConsts.DepthUnpackConsts (ie. it's legitimate to pass it)
        subpass.SetFragShader(Pass::FragShaderData("ASSAO.hlsl", &m_UB[0], defines, qualityLevel < 0 ? "PSPrepareDepthsHalf" : "PSPrepareDepths", "ps_5_0"));

        subpass.SetSize(halfW, halfH);

        subPassSetups.push_back(subpass);
    }

    if (qualityLevel > 1)
    {
        SubPassSetup subpass(templateData, "assao-depth-mips");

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
            sprintf_s(passName, "assao-depth-mips-%d", i);

            SubPassSetup subpass(templateData, passName);

            // ok these imply our outputs and inputs need to be able to take mip levels
            // outputs: m_halfDepthsMipViews[0..3][i].RTV
            // inputs : m_halfDepthsMipViews[0..3][i - 1].SRV
            // shader : m_pixelShaderPrepareDepthMip[i - 1] << actually PSPrepareDepthMip[i]

            subpass.AddColourOutput(halfDepths[0], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);
            subpass.AddColourOutput(halfDepths[1], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);
            subpass.AddColourOutput(halfDepths[2], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);
            subpass.AddColourOutput(halfDepths[3], BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_R_Float, nullptr, mipLevels, i);

            subpass.AddFragColourPassInput(sourceNames[0], halfDepths[0], i - 1, 0);
            subpass.AddFragColourPassInput(sourceNames[1], halfDepths[1], i - 1, 0);
            subpass.AddFragColourPassInput(sourceNames[2], halfDepths[2], i - 1, 0);
            subpass.AddFragColourPassInput(sourceNames[3], halfDepths[3], i - 1, 0);

            subpass.SetVertShader("CopyVertex.hlsl");
            subpass.SetFragShader(Pass::FragShaderData("ASSAO.hlsl", /*nullptr*/&m_UB[0], defines, shaderName[i], "ps_5_0"));

            subPassSetups.push_back(subpass);
        }
    }

    const char* finalRT = "g_FinalSSAO";
    for (int pass = 0; pass < 4; ++pass)
    {
        char passName[256];

        if ((qualityLevel < 0) && ((pass == 1 || pass == 2)))
        {
            // fudge: we can skip these passes, but writing something to keep SubPass from grumping
            // since we only write to layer 0 and 2 that means layers 1 and 2 don't have consistent 'isFirstReference'
            // as a workaround i have this dummy pass which writes /something/ there
            sprintf_s(passName, "assao-pass-%d-fudge", pass);

            SubPassSetup subpass(templateData, passName);
            subpass.AddColourOutput(finalRT, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_RG_U8_Linear, nullptr, 1, 0, 1, pass);

            subpass.SetVertShader("CopyVertex.hlsl");
            subpass.SetFragShader(Pass::FragShaderData("WritePixel.hlsl"));
            subpass.SetSize(halfW, halfH);

            subPassSetups.push_back(subpass);
            continue;
        }

        int blurPasses = m_settings.BlurPassCount;
        if (qualityLevel < 0)
            blurPasses = std::min(blurPasses, 1);

        const char* pingRT = "pingPongHalfResultsA";
        const char* pongRT = "pingPongHalfResultsB";

        // generate
        {
            sprintf_s(passName, "assao-pass-%d-generate", pass);
            SubPassSetup subpass(templateData, passName);

            // added g_depthTexture here and it didn't error on dx. why
            // ok, i /will/ use normals, but largely because i can't uav output from previous pass
            subpass.AddFragColourPassInput("g_ViewspaceDepthSource", halfDepths[pass]);
            subpass.AddFragColourPassInput("g_NormalmapSource", "mainScene-normal");

            subpass.AddFragCustomSampler("g_PointMirrorSampler", pointMirrorSampler);
            subpass.AddFragCustomSampler("g_ViewspaceDepthTapSampler", viewspaceDepthTapSampler);

            // can be r16_float, but we don't have that atm
            // note: currently we only use the first mip level, making space for later
            // RG8_UNORM would be fine
            const char* output  = (blurPasses == 0) ? finalRT : pingRT;
            uint32_t numLayers  = (blurPasses == 0) ? 4       : 1;      // TODO: shouldn't this be ?1:4
            uint32_t layerIndex = (blurPasses == 0) ? pass    : 0;

            subpass.AddColourOutput(output, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_RG_U8_Linear, nullptr, 1, 0, numLayers, layerIndex);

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
            subpass.SetVertShader("CopyVertex.hlsl");
            subpass.SetFragShader(Pass::FragShaderData("ASSAO.hlsl", &m_UB[pass], defines, generateShaderName, "ps_5_0"));

            subpass.SetSize(halfW, halfH);

            subPassSetups.push_back(subpass);
        }

        // blur
        if (blurPasses > 0)
        {
            int wideBlursRemaining = std::max(0, blurPasses - 2);

            for (int i = 0; i < blurPasses; ++i)
            {
                sprintf_s(passName, "assao-pass-%d-blur-%d", pass, i);
                SubPassSetup subpass(templateData, passName);

                subpass.AddFragColourPassInput("g_BlurInput", "pingPongHalfResultsA", 0/*, pass << we only have 1 layer, don't use pass */);
                subpass.AddFragCustomSampler("g_LinearClampSampler", linearClampSampler); // pretty sure this is the default, but setting to be sure
                subpass.AddFragCustomSampler("g_PointMirrorSampler", pointMirrorSampler);

                // as per pingPongHalfResultsB, format could be better
                const char* output  = (i == (blurPasses-1)) ? finalRT : pongRT;
                uint32_t numLayers  = (i == (blurPasses-1)) ? 4       : 1;
                uint32_t layerIndex = (i == (blurPasses-1)) ? pass    : 0;
                subpass.AddColourOutput(output, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_RG_U8_Linear, nullptr, 1, 0, numLayers, layerIndex);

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

                subpass.SetVertShader("CopyVertex.hlsl");
                subpass.SetFragShader(Pass::FragShaderData("ASSAO.hlsl", &m_UB[pass], defines, blurShaderName, "ps_5_0"));

                subpass.SetSize(halfW, halfH);

                subPassSetups.push_back(subpass);

                std::swap(pingRT, pongRT);
            }
        }
    }

#if 0
    // apply: to something only visible in rdoc which can't mess up output
    {
        SubPassSetup subpass(templateData, "assao-non-smart-half-apply");

        subpass.AddFragColourPassInput("g_FinalSSAO", "final");
        subpass.AddFragCustomSampler("g_LinearClampSampler", linearClampSampler); // pretty sure this is the default, but setting to be sure

        subpass.AddColourOutput("assao-out", BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_ARGB_U8);

        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader(Pass::ShaderData("ASSAO.hlsl", nullptr, defines, "PSNonSmartHalfApply", "ps_5_0"));

        subpass.SetSize(halfW, halfH);

        subPassSetups.push_back(subpass);
    }

    // add a dummy copy otherwise it'll use a reduced output in the next pass (we don't actually have an output)
    {
        SubPassSetup subpass(templateData, "assao-dummy-copy");

        subpass.AddFragColourPassInput("g_colourTexture", SubPassSetup::AttachmentNameSource);
        subpass.AddColourOutput("dummy-out");

        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader("CopyPixel.hlsl");

        subpass.SetIsResult();
        subPassSetups.push_back(subpass);
    }
#else
    // apply: to source, as a multiply
    {
        SubPassSetup subpass(templateData, "assao-apply");

        subpass.AddFragColourPassInput("g_FinalSSAO", finalRT, TextureViewData::AllMips, TextureViewData::AllLayers); // expects Texture2DArray, so give all slices
        subpass.AddFragCustomSampler("g_LinearClampSampler", linearClampSampler); // pretty sure this is the default, but setting to be sure

        subpass.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_Multiply); // blend with original pass input
        
        #if 1 // looks a bit severe on the skybox, so add stencil test
        subpass.AddDepthOutput(SubPassSetup::AttachmentNameDepth);
        subpass.SetDepthWrite(false); // tbh it's kinda weird that is the default in postproc. i guess it makes sense for callback passes
        subpass.SetStencilTest(Pass::StencilTest_IfSet);
        #endif

        const char* applyShaderName;
        Pass::UniformData* ub = nullptr;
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

        subpass.SetVertShader("CopyVertex.hlsl");
        subpass.SetFragShader(Pass::FragShaderData("ASSAO.hlsl", ub, defines, applyShaderName, "ps_5_0"));

        subpass.SetIsResult();

        subPassSetups.push_back(subpass);
    }
#endif
}

float Clamp(const float val, const float min, const float max)
{
    return std::min(std::max(val, min), max);
}

void ASSAOPass::Update(const TemplateData& templateData)
{
    Camera* camera = Device::Get()->GetCamera();

    if (camera) // null on Attach()
    {
        for(int i = 0; i < 4; ++i)
            UpdateConstants(templateData, camera, i, m_CB[i], m_UB[i]);
    }
}

void ASSAOPass::UpdateConstants(const TemplateData& templateData, class Camera* camera, const int pass, ASSAOConstants& constants, UniformData& uniformData)
{
    // replaces 'inputs'
    bool MatricesRowMajorOrder = true;  // their samples default to this
    bool generateNormals = true;        // we don't need to, but works consistently in forward and deferred if we do
    float NormalsUnpackMul =  2.0f;     // normals are packed in argb8
    float NormalsUnpackAdd = -1.0f;

    const DirectX::XMMATRIX& proj = (DirectX::XMMATRIX&)camera->GetProjMatrix();

    float halfWidth      = (float)templateData.m_width  / 2.0f;
    float halfHeight     = (float)templateData.m_height / 2.0f;
    float quarterWidth   = (float)templateData.m_width  / 4.0f;
    float quarterHeight  = (float)templateData.m_height / 4.0f;

    // adapted from ASSAODX11::UpdateConstants()
    constants.ViewportPixelSize     = DirectX::XMFLOAT2(1.0f / (float)templateData.m_width, 1.0f / (float)templateData.m_height);
    constants.HalfViewportPixelSize = DirectX::XMFLOAT2(1.0f / (float)halfWidth,            1.0f / (float)halfHeight);

    constants.Viewport2xPixelSize        = DirectX::XMFLOAT2(constants.ViewportPixelSize.x   * 2.0f,  constants.ViewportPixelSize.y   * 2.0f );
    constants.Viewport2xPixelSize_x_025  = DirectX::XMFLOAT2(constants.Viewport2xPixelSize.x * 0.25f, constants.Viewport2xPixelSize.y * 0.25f);

    float depthLinearizeMul = (MatricesRowMajorOrder) ? (-proj.r[3].m128_f32[2]) : (-proj.r[2].m128_f32[3]);           // float depthLinearizeMul = ( clipFar * clipNear ) / ( clipFar - clipNear );
    float depthLinearizeAdd = (MatricesRowMajorOrder) ? ( proj.r[2].m128_f32[2]) : ( proj.r[2].m128_f32[2]);           // float depthLinearizeAdd = clipFar / ( clipFar - clipNear );
    // correct the handedness issue. need to make sure this below is correct, but I think it is.
    if (depthLinearizeMul * depthLinearizeAdd < 0)
        depthLinearizeAdd = -depthLinearizeAdd;
    constants.DepthUnpackConsts = DirectX::XMFLOAT2(depthLinearizeMul, depthLinearizeAdd);

    float tanHalfFOVY = 1.0f / proj.r[1].m128_f32[1];    // = tanf( drawContext.Camera.GetYFOV( ) * 0.5f );
    float tanHalfFOVX = 1.0F / proj.r[0].m128_f32[0];    // = tanHalfFOVY * drawContext.Camera.GetAspect( );
    constants.CameraTanHalfFOV = DirectX::XMFLOAT2(tanHalfFOVX, tanHalfFOVY);

    constants.NDCToViewMul = DirectX::XMFLOAT2(constants.CameraTanHalfFOV.x * 2.0f, constants.CameraTanHalfFOV.y * -2.0f);
    constants.NDCToViewAdd = DirectX::XMFLOAT2(constants.CameraTanHalfFOV.x * -1.0f, constants.CameraTanHalfFOV.y * 1.0f);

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

    constants.PerPassFullResCoordOffset = DirectX::XMINT2(pass % 2, pass / 2);
    constants.PerPassFullResUVOffset = DirectX::XMFLOAT2(((pass % 2) - 0.0f) / templateData.m_width, ((pass / 2) - 0.0f) / templateData.m_height);

    constants.InvSharpness = Clamp(1.0f - m_settings.Sharpness, 0.0f, 1.0f);
    constants.PassIndex = pass;
    constants.QuarterResPixelSize = DirectX::XMFLOAT2(1.0f / (float)quarterWidth, 1.0f / (float)quarterHeight);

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

        constants.PatternRotScaleMatrices[subPass] = DirectX::XMFLOAT4(scale * ca, scale * -sa, -scale * sa, -scale * ca);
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

void ASSAOPass::TweakEventRaised(int id)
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
            // cheekily trigger full PassChain update
            id = Callback_BaseToggled;
        }
    }

    return Pass::TweakEventRaised(id);
}
