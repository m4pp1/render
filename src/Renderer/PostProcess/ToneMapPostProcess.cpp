/*
 * see https://mynameismjp.wordpress.com/2010/04/30/a-closer-look-at-tone-mapping/
 * - HABLE is the john hable's (uncharted 2) setup. exposure and white balance
 *   both additions from the RenderMonkey scene here: http://filmicgames.com/archives/6
 *   i ended up with the values from here: http://frictionalgames.blogspot.co.uk/2012/09/tech-feature-hdr-lightning.html
 *   as MJP's seem to differ, giving quite a washed out look.
 *
 *   imo: most obviously this adds some toe, so we get nicer blacks and pretty much works as-is.
 *
 * - with it disabled, we use the set from STEVEM's reply to mjp's post
 *   decreasing the toe and shoulder values gives you more of each.
 *   reducing the the mid values (A and D) is a good starting point IMO, the maybe up B and C a bit
 *   he reckons he's managed to remove the pow(2.2), which i'm not actually
 *   doing anyway (though iirc the conversion from srgb/float buffers to the
 *   back buffer format does result in a pow(1/2.2)
 *
 *   imo: this is a lot easier to tweak, though see above notes
 *
 * DYNAMIC_EXPOSURE define uses repeated downscaling of the render output to get the scene luminance,
 * we compare this against a baseline, then use it to contribute to an overall luminance scale
 * to simulate exposure (or the pupil size adjusting as we enter a light room from a dark one).
 * should probably also interpolate this, per CalcAdaptedLumPS () in http://www.xnainfo.com/content.php?content=28#download (beware: domain swatted!)
 */

#include "stdafx.h"
#include "Renderer/PostProcess/ToneMapPostProcess.h"

#define HABLE
#define TONEMAP_DEBUG

const int NumVertex = 4;
PostProcess::Vertex s_reducedQuadVertexBuffer[NumVertex] = // block copy of s_quadVertexBuffer
{
    //  position    m_texCoord
    { { 0.8f, 0.8f, 0 },{ 0, 1 } },
    { { 0.8f, 0.9f, 0 },{ 0, 0 } },
    { { 0.9f, 0.8f, 0 },{ 1, 1 } },
    { { 0.9f, 0.9f, 0 },{ 1, 0 } },
};

ToneMapProcess::ToneMapProcess()
    : PostProcess("ToneMap")
    , m_tau(0.85f)
{
    m_applyFragCB.m_maxLum = 0.65f;
    m_applyFragCB.m_lumContribution = 0.5f;
#ifdef HABLE
    m_applyFragCB.m_a = 0.22f;//0.15f;
    m_applyFragCB.m_b = 0.3f;// 0.5f;
    m_applyFragCB.m_c = 0.1f;
    m_applyFragCB.m_d = 0.2f;
    m_applyFragCB.m_e = 0.01f;// 0.02f;
    m_applyFragCB.m_f = 0.3f;
    m_applyFragCB.m_exposureBias = 1.5f;//2.0f;
    m_applyFragCB.m_w = 11.2f;
#else
    m_applyFragCB.m_a = 10.0f;
    m_applyFragCB.m_b = 0.3f;
    m_applyFragCB.m_c = 0.5f;
    m_applyFragCB.m_d = 1.5f;
#endif


    RegisterRangedFloat("PostProc.ToneMap.MaxLum (maximum luminance to divide calculated luminance by)", m_applyFragCB.m_maxLum, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.LumContrib (how much calculated luminance contributes to exposure)", m_applyFragCB.m_lumContribution, 0, 1);
#ifdef HABLE
    RegisterRangedFloat("PostProc.ToneMap.A", m_applyFragCB.m_a, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.B", m_applyFragCB.m_b, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.C", m_applyFragCB.m_c, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.D", m_applyFragCB.m_d, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.E", m_applyFragCB.m_e, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.F", m_applyFragCB.m_f, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.exposure (global multiplier)", m_applyFragCB.m_exposureBias, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.W (white point)", m_applyFragCB.m_w, 0, 20);
#else
    RegisterRangedFloat("PostProc.ToneMap.A", m_applyFragCB.m_a, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.B toe", m_applyFragCB.m_b, 0, 2);
    RegisterRangedFloat("PostProc.ToneMap.C shoulder", m_applyFragCB.m_c, 0, 2);
    RegisterRangedFloat("PostProc.ToneMap.D", m_applyFragCB.m_d, 0.01f, 10);
#endif

    RegisterRangedFloat("PostProc.ToneMap.Tau (luminance adaption rate)", m_tau, 0, 1);
}

void ToneMapProcess::GatherPassSetups(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    std::string lastPass = AddReducePasses(templateData, passSetups);
    AddOneShotLastLowerstPass(templateData, passSetups);
    AddAdaptPass(templateData, passSetups, lastPass);
    AddToneMapPass(templateData, passSetups);
    AddUpdateLastLowestPass(templateData, passSetups);
    AddDebugPass(templateData, passSetups);

    if (DummyPass)
    {
        // dummy pass, because we need an output
        PassSetup passSetup(templateData, "tonemap-final");
        passSetup.AddColourInput(PassSetup::AttachmentNameSource);
        passSetup.AddColourOutput("dummyTarget");
        passSetup.SetVertShader("CopyVertex.hlsl");
        passSetup.SetFragShader("CopyPixel.hlsl");
        passSetup.SetIsResult();
        passSetups.push_back(passSetup);
    }
}

void ToneMapProcess::Update(const TemplateData& templateData)
{
    m_adaptedLumFragCB.m_dt = 1.0f / 60.0f; // TODO: fix me
    m_adaptedLumFragCB.m_tau = m_tau;

    m_adaptedLumFragUB.m_dirty = true;

    // TODO: don't need to update constantly
    m_applyFragUB.m_dirty = true;
}

std::string ToneMapProcess::AddReducePasses(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    std::string lastPassName;
    unsigned int inputW = templateData.m_width;
    unsigned int inputH = templateData.m_height;

    unsigned int minDim = std::min(inputW, inputH);
    unsigned int numReduce = 1;
    while ((1U << numReduce) < minDim)
        numReduce++;

    m_reduceVert4.clear();
    m_reduceVert4.reserve(numReduce);

    unsigned int outputW = 1 << numReduce;
    unsigned int outputH = 1 << numReduce;
    for (int i = 0; true; ++i)
    {
        outputW = std::max(1U, outputW / 2U);
        outputH = std::max(1U, outputH / 2U);

        ReduceVert4 reduceVert4;
        float xstep = 1.0f / std::max(1.0f, (float)(inputW));
        float ystep = 1.0f / std::max(1.0f, (float)(inputH));
        float xmin = xstep / 2.0f, xmax = 1.0f - xstep / 2.0f;
        float ymin = ystep / 2.0f, ymax = 1.0f - ystep / 2.0f;

        reduceVert4.v[0].pos = DirectX::XMFLOAT3(-1, -1, 0);
        reduceVert4.v[0].uv = DirectX::XMFLOAT2(xmin, ymax);

        reduceVert4.v[1].pos = DirectX::XMFLOAT3(-1, 1, 0);
        reduceVert4.v[1].uv = DirectX::XMFLOAT2(xmin, ymin);

        reduceVert4.v[2].pos = DirectX::XMFLOAT3(1, -1, 0);
        reduceVert4.v[2].uv = DirectX::XMFLOAT2(xmax, ymax);

        reduceVert4.v[3].pos = DirectX::XMFLOAT3(1, 1, 0);
        reduceVert4.v[3].uv = DirectX::XMFLOAT2(xmax, ymin);

        m_reduceVert4.push_back(reduceVert4);

        char passName[256];
        sprintf_s(passName, "tonemap-reduce-%d", i);
        PassSetup passSetup(templateData, passName);

        char inputName[256], outputName[256];
        if (!i)
            strcpy_s(inputName, PassSetup::AttachmentNameSource);
        else
            sprintf_s(inputName, "Reduce%d", i - 1);
        sprintf_s(outputName, "Reduce%d", i);

        passSetup.AddColourInput(inputName);
        passSetup.AddColourOutput(outputName);
        passSetup.SetVertexData(m_reduceVert4.back().v);
        passSetup.SetVertShader("CopyVertex.hlsl");
        passSetup.SetFragShader("CopyPixel.hlsl");
        passSetup.SetSize(outputW, outputH);
        passSetups.push_back(passSetup);

        inputW = outputW;
        inputH = outputH;

        if (outputW == 1 && outputH == 1)
        {
            lastPassName = outputName;
            break;
        }
    }

    return lastPassName;
}

void ToneMapProcess::AddOneShotLastLowerstPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    // we don't need any texture inputs or ubos, so create something to avoid breakage
    m_oneShotDummyUB.Init(&m_oneShotDummyCB, sizeof(m_oneShotDummyCB));

    // since adapt needs to reference lastLowest before it's been written
    // we need to create the output early, but only initialise it once.
    // this also conveniently gives us the chance to clear it.
    PassSetup passSetup(templateData, "tonemap-oneshot-last-lowest");
    passSetup.AddColourOutput("tonemap-last-lowest");
    passSetup.SetVertShader("CopyVertex.hlsl");
    passSetup.SetFragShader("WritePixel.hlsl", &m_oneShotDummyUB); // write 0
    passSetup.SetSize(1, 1);
    passSetup.SetOneShot();
    passSetups.push_back(passSetup);
}

void ToneMapProcess::AddAdaptPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups, const std::string& lastPassName)
{
    PassSetup passSetup(templateData, "tonemap-adapt");

    m_adaptedLumFragUB.Init(&m_adaptedLumFragCB, sizeof(m_adaptedLumFragCB));

    passSetup.AddColourInput(lastPassName.c_str());
    passSetup.AddColourInput("tonemap-last-lowest");
    passSetup.AddColourOutput("tonemap-adapt");
    passSetup.SetVertShader("CopyVertex.hlsl", nullptr, "NO_UV_WRITE");
    passSetup.SetFragShader("ToneMapCalcAdaptedLumPixel.hlsl", &m_adaptedLumFragUB);
    passSetup.SetSize(1, 1);
    passSetups.push_back(passSetup);
}

void ToneMapProcess::AddToneMapPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    PassSetup passSetup(templateData, "tonemap-apply");
    std::string defines;

#ifdef HABLE
    defines = "HABLE";
#endif

#ifdef TONEMAP_DEBUG
    if (defines.length())
        defines += ",DYNAMIC_EXPOSURE";
#endif

    if (defines.length())
        defines += ",TONEMAP_DEBUG";

    m_applyFragUB.Init(&m_applyFragCB, sizeof(m_applyFragCB));

    passSetup.AddColourInput(PassSetup::AttachmentNameSource);
    passSetup.AddColourInput("tonemap-adapt");
#ifdef TONEMAP_DEBUG
    passSetup.AddColourOutput("tonemap-output");
#endif
    passSetup.AddColourOutput("tonemap-debug"); // lol, all outputs have to be the same size, so this is comically enormous
    passSetup.SetVertShader("CopyVertex.hlsl");
    passSetup.SetFragShader("ToneMapPixel.hlsl", &m_applyFragUB, defines.c_str());
    if (!DummyPass)
        passSetup.SetIsResult();
    passSetups.push_back(passSetup);
}

void ToneMapProcess::AddUpdateLastLowestPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
    PassSetup passSetup(templateData, "tonemap-update-last-lowest");

    passSetup.AddColourInput("tonemap-adapt");
    passSetup.AddColourOutput("tonemap-last-lowest"); // why "lowest", i can't even remember :S
    passSetup.SetVertShader("CopyVertex.hlsl");
    passSetup.SetFragShader("CopyPixel.hlsl");
    passSetup.SetSize(1, 1);
    passSetups.push_back(passSetup);
}

void ToneMapProcess::AddDebugPass(const TemplateData& templateData, std::vector<PassSetup>& passSetups)
{
#ifdef TONEMAP_DEBUG
    PassSetup passSetup(templateData, "tonemap-debug");
#if 1
    passSetup.AddColourInput("tonemap-debug"); // ramp
#else
    passSetup.AddColourInput("tonemap-last-lowest"); // lum
#endif
    passSetup.AddColourOutput("tonemap-output");
    passSetup.SetVertShader("CopyVertex.hlsl");
    passSetup.SetFragShader("CopyPixel.hlsl");
    passSetup.SetVertexData(s_reducedQuadVertexBuffer);
    passSetup.SetOutputBlend(BlendMode_Add);
    passSetups.push_back(passSetup);
#endif
}
