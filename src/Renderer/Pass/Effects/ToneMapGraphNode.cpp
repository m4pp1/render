/*
 * see https://mynameismjp.wordpress.com/2010/04/30/a-closer-look-at-tone-mapping/
 * - uses john hable's (uncharted 2) setup. exposure and white balance
 *   both additions from the RenderMonkey scene here: http://filmicgames.com/archives/6
 * - hable's slides: https://www.slideshare.net/ozlael/hable-john-uncharted2-hdr-lighting
 *   and video: https://www.gdcvault.com/play/1012351/Uncharted-2-HDR
 *   mmmm, page 97 for ramps
 *   p142 gives formula and descriptions, p143 gives values
 * - live are from MJP's sample https://mynameismjp.wordpress.com/the-museum/samples-tutorials-tools/xna-hdr/
 *   (last zip, ToneMapping.cpp), and are also the ones from hable's slides
 * - the commented out ones are from http://frictionalgames.blogspot.co.uk/2012/09/tech-feature-hdr-lightning.html
 *
 *   imo: most obviously this adds some toe, so we get nicer blacks and pretty much works as-is.
 *
 * DYNAMIC_EXPOSURE define uses repeated downscaling of the render output to get the scene luminance,
 * we compare this against a baseline, then use it to contribute to an overall luminance scale
 * to simulate exposure (or the pupil size adjusting as we enter a light room from a dark one).
 * should probably also interpolate this, per CalcAdaptedLumPS () in http://www.xnainfo.com/content.php?content=28#download (beware: domain swatted!)
 */

#include "stdafx.h"
#include "Renderer/Pass/Effects/ToneMapGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#include "RenderAPI/Device.h"

#define TONEMAP_DEBUG

const int NumVertex = 4;
const float h = 0.2f;
GraphNode::Vertex s_reducedQuadVertexBuffer[NumVertex] = // block copy of s_quadVertexBuffer
{
    //  position    m_texCoord
    { { 0.7f, 0.9f - h, 0 },{ 0, 1 } },
    { { 0.7f, 0.9f,     0 },{ 0, 0 } },
    { { 0.9f, 0.9f - h, 0 },{ 1, 1 } },
    { { 0.9f, 0.9f,     0 },{ 1, 0 } },
};

ToneMapGraphNode::ToneMapGraphNode()
    : GraphNode("ToneMap")
    , m_tau(0.85f)
{
    m_applyFragCB.m_maxLum = 0.65f;
    m_applyFragCB.m_lumContribution = 0.5f;

    m_applyFragCB.m_a = 0.22f;//0.15f;
    m_applyFragCB.m_b = 0.3f;// 0.5f;
    m_applyFragCB.m_c = 0.1f;
    m_applyFragCB.m_d = 0.2f;
    m_applyFragCB.m_e = 0.01f;// 0.02f;
    m_applyFragCB.m_f = 0.3f;
    m_applyFragCB.m_exposureBias = 1.5f;//2.0f;
    m_applyFragCB.m_w = 11.2f;

    RegisterRangedFloat("PostProc.ToneMap.MaxLum (maximum luminance to divide calculated luminance by)", m_applyFragCB.m_maxLum, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.LumContrib (how much calculated luminance contributes to exposure)", m_applyFragCB.m_lumContribution, 0, 1);

    RegisterRangedFloat("PostProc.ToneMap.A (shoulder strength)", m_applyFragCB.m_a, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.B (linear strength)", m_applyFragCB.m_b, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.C (linear angle)", m_applyFragCB.m_c, 0, 1);
    RegisterRangedFloat("PostProc.ToneMap.D (toe strength)", m_applyFragCB.m_d, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.E (toe numerator)", m_applyFragCB.m_e, 0.01f, 0.05f);
    RegisterRangedFloat("PostProc.ToneMap.F (toe denominator)", m_applyFragCB.m_f, 0.01f, 1);
    RegisterRangedFloat("PostProc.ToneMap.exposure (global multiplier)", m_applyFragCB.m_exposureBias, 0, 10);
    RegisterRangedFloat("PostProc.ToneMap.W (white point)", m_applyFragCB.m_w, 0, 20);

    RegisterRangedFloat("PostProc.ToneMap.Tau (luminance adaption rate)", m_tau, 0, 1);
}

void ToneMapGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    std::string lastPass = AddReducePasses(templateData, passSetups);
    AddOneShotLastLowerstPass(templateData, passSetups, lastPass);
    AddAdaptPass(templateData, passSetups, lastPass);
    AddToneMapPass(templateData, passSetups);
    AddUpdateLastLowestPass(templateData, passSetups);
    AddDebugPass(templateData, passSetups);

    float halfWidth =
        (s_reducedQuadVertexBuffer[1].pos.y - s_reducedQuadVertexBuffer[0].pos.y) *
        Device::Get()->GetWidth();
    float xEnd = s_reducedQuadVertexBuffer[2].pos.x;
    float xStart = xEnd - (halfWidth / Device::Get()->GetHeight());
    s_reducedQuadVertexBuffer[0].pos.x = xStart;
    s_reducedQuadVertexBuffer[1].pos.x = xStart;

    if (DummyPass)
    {
        // dummy pass, because we need an output
        GraphBuilder::PassSetup setup(templateData, "tonemap-final");
        setup.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        setup.AddColourOutput("dummyTarget");
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        setup.SetIsResult();
        passSetups.push_back(setup);
    }
}

void ToneMapGraphNode::Update(const TemplateData& templateData)
{
    m_adaptedLumFragCB.m_dt = 1.0f / 60.0f; // TODO: fix me
    m_adaptedLumFragCB.m_tau = m_tau;

    m_adaptedLumFragUB.m_dirty = true;

    // TODO: don't need to update constantly
    m_applyFragUB.m_dirty = true;
}

std::string ToneMapGraphNode::AddReducePasses(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    using namespace GraphBuilder;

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

        reduceVert4.v[0].pos = glm::vec3(-1, -1, 0);
        reduceVert4.v[0].uv = glm::vec2(xmin, ymax);

        reduceVert4.v[1].pos = glm::vec3(-1, 1, 0);
        reduceVert4.v[1].uv = glm::vec2(xmin, ymin);

        reduceVert4.v[2].pos = glm::vec3(1, -1, 0);
        reduceVert4.v[2].uv = glm::vec2(xmax, ymax);

        reduceVert4.v[3].pos = glm::vec3(1, 1, 0);
        reduceVert4.v[3].uv = glm::vec2(xmax, ymin);

        m_reduceVert4.push_back(reduceVert4);

        char passName[256];
        sprintf(passName, "tonemap-reduce-%d", i);
        GraphBuilder::PassSetup setup(templateData, passName);

        char inputName[256], outputName[256];
        if (!i)
            strcpy(inputName, GraphBuilder::PassSetup::AttachmentNameSource);
        else
            sprintf(inputName, "tonemap-reduce%d", i - 1);
        sprintf(outputName, "tonemap-reduce%d", i);

        setup.AddFragColourPassInput("g_colourTexture", inputName);
        setup.AddColourOutput(outputName);
        setup.SetConstVertexData(m_reduceVert4.back().v);
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        setup.SetSize(outputW, outputH);
        passSetups.push_back(setup);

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

void ToneMapGraphNode::AddOneShotLastLowerstPass(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups, const std::string& lastPassName)
{
    using namespace GraphBuilder;

    // since adapt needs to reference lastLowest before it's been written
    // we need to create the output early, but only initialise it once.
    //
    // we could clear it, if we wanted a fade up from black, but since we rebuild the postproc entirely whenever a PostProcess is toggled
    // it's less distracting to just copy the current value
    GraphBuilder::PassSetup setup(templateData, "tonemap-oneshot-last-lowest");
    setup.AddFragColourPassInput("g_colourTexture", lastPassName.c_str());
    setup.AddColourOutput("tonemap-last-lowest");
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader("CopyPixel.hlsl");
    setup.SetSize(1, 1);
    setup.SetOneShot();
    passSetups.push_back(setup);
}

void ToneMapGraphNode::AddAdaptPass(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups, const std::string& lastPassName)
{
    GraphBuilder::PassSetup setup(templateData, "tonemap-adapt");

    m_adaptedLumFragUB.Init("cbEffect", &m_adaptedLumFragCB, sizeof(m_adaptedLumFragCB));

    setup.AddFragColourPassInput("g_currTexture", lastPassName.c_str());
    setup.AddFragColourPassInput("g_lastTexture", "tonemap-last-lowest");
    setup.AddColourOutput("tonemap-adapt");
    setup.SetVertShader(GraphBuilder::VertShaderData("CopyVertex.hlsl", nullptr, "NO_UV_WRITE"));
    setup.SetFragShader(GraphBuilder::FragShaderData("ToneMapCalcAdaptedLumPixel.hlsl", &m_adaptedLumFragUB));
    setup.SetSize(1, 1);
    passSetups.push_back(setup);
}

void ToneMapGraphNode::AddToneMapPass(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& subPassSetups)
{
    GraphBuilder::PassSetup setup(templateData, "tonemap-apply");
    std::string defines;

    defines += ",DYNAMIC_EXPOSURE";

    m_applyFragUB.Init("cbEffect", &m_applyFragCB, sizeof(m_applyFragCB));

    setup.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
    setup.AddFragColourPassInput("g_downscaleTexture", "tonemap-adapt");
    setup.AddColourOutput("tonemap-output");
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader(GraphBuilder::FragShaderData("ToneMapPixel.hlsl", &m_applyFragUB, defines.c_str()));
    if (!DummyPass)
        setup.SetIsResult();
    subPassSetups.push_back(setup);
}

void ToneMapGraphNode::AddUpdateLastLowestPass(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    GraphBuilder::PassSetup passSetup(templateData, "tonemap-update-last-lowest");

    passSetup.AddFragColourPassInput("g_colourTexture", "tonemap-adapt");
    passSetup.AddColourOutput("tonemap-last-lowest"); // why "lowest", i can't even remember :S
    passSetup.SetVertShader("CopyVertex.hlsl");
    passSetup.SetFragShader("CopyPixel.hlsl");
    passSetup.SetSize(1, 1);
    passSetups.push_back(passSetup);
}

void ToneMapGraphNode::AddDebugPass(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    GraphBuilder::PassSetup setup(templateData, "tonemap-debug");
#ifdef TONEMAP_DEBUG
    std::string defines;
    defines += ",TONEMAP_DEBUG";
    defines += ",DYNAMIC_EXPOSURE";

    //dont_need_to_fill_slots_with_reflection:setup.AddFragColourPassInput("g_colourTexture", "tonemap-adapt"); // dummy colour texture for slot 0
    setup.AddFragColourPassInput("g_downscaleTexture", "tonemap-adapt");
    setup.AddColourOutput("tonemap-output", BlendMode_Alpha, GraphBuilder::LoadOp_Load);
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader(GraphBuilder::FragShaderData("ToneMapPixel.hlsl", &m_applyFragUB, defines.c_str()));
#else
    setup.AddFragColourPassInput("tonemap-last-lowest"); // lum
    setup.AddColourOutput("tonemap-output");
    setup.SetVertShader("CopyVertex.hlsl");
    setup.SetFragShader("CopyPixel.hlsl");
#endif
    setup.SetConstVertexData(s_reducedQuadVertexBuffer);
    passSetups.push_back(setup);
}
