#include "stdafx.h"
#include "Renderer/Pass/Utility/DebugGraphNode.h"
#include "Renderer/Pass/Base/GraphBuilder.h"
#ifndef GRAPH_BUILDER_DISABLE_LEGACY
#include "Renderer/Pass/Base/GraphBuilderLegacy.h"
#endif
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Renderer/DebugUtil/DebugQuad.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Core/Camera/Shadows.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "Maths/Bounds.h"
#include "System/Input.h"
#include "System/Log.h"

#define USE_RENDER_PASS_FOR_INPUT // works with a filthy hack caveat

#define DEBUG_RENDER_TEXTURE

#define DEBUG_PASS_TIME_SMOOTHING

DebugGraphNode::DebugGraphNode()
    : GraphNode("debug")
    , m_borderTop(0)
    , m_borderBot(0)
    , m_beginViewCalled(false)
    , m_lastButtons(0)
    , m_debugQueue(new DebugQueue)
    , m_needsZBufferConvert(false)
    , m_needsZBufferConvertInv(!m_needsZBufferConvert)
{
}

DebugGraphNode::~DebugGraphNode()
{
    delete m_debugQueue;
}

bool DebugGraphNode::Build(GraphBuilder2::Builder& builder, const GraphBuilder2::BuilderParams& builderParams)
{
#if 1
    GraphBuilder2::ResourceHandle hSource = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Source);
    GraphBuilder2::ResourceHandle hDepth  = builder.FindResourceByEnum(GraphBuilder2::StandardInputs::Depth);

    GraphBuilder2::ResourceHandle hOverlayTarget = hSource;
    GraphBuilder2::ResourceHandle hLinearisedZBuffer = builder.CreateColourOutput("debugpass_fixed_zbuffer", 1, 1);

    GraphBuilder2::Builder::OutputScale nativeOutputScale;
    nativeOutputScale.m_fromBuilderParams = false;
    nativeOutputScale.m_sizeX = Device::Get()->GetUnscaledWidth();
    nativeOutputScale.m_sizeY = Device::Get()->GetUnscaledHeight();
    nativeOutputScale.m_sizeZ = 1;
    GraphBuilder2::ResourceHandle hNativeResolutionOutput = builder.CreateColourOutput("debugNativeResOutput", 1, 1, DeviceRenderTargetFormat_DefaultColourTarget, &nativeOutputScale);

    // TODO: at some point, rework this to somehow get pass handles
    int subPassIndex = 0;
    m_copyZBufferSubPassIndex = -1;
    m_overlaySubPassIndexDefault = -1;
    m_overlaySubPassIndexZBuffer = -1;

    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hLinearisedZBuffer, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("DebugRenderDepth.hlsl"); // fka LineariseDepthPixel
        setup.m_enabledFlagPtr = &m_needsZBufferConvert;
        builder.AddPass("copy if zbuffer", setup);

        m_copyZBufferSubPassIndex = subPassIndex; subPassIndex++;
    }

    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hSource, GraphBuilder::LoadOp_Load));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hDepth,  GraphBuilder::LoadOp_Load));
        setup.m_callbackID = Callback_DepthTest;
        builder.AddPass("debug with depthtest", setup);

        subPassIndex++;
    }

    unsigned int downscale = Device::Get()->GetDownscale();
    if (downscale)
    {
        // HACK: because we SetSize(), technically all subsequent renders to this target will 
        // have the wrong TemplateData.m_width/height - see comment in Graph::Attach_AddNode().
        // in practice, only our overlay pass and copy remain and they don't read them.
        // TODO: at a push i think it might be possible to use target the backbuffer here
        //       and remove the final copy (i /think/ we could overlay render to the backbuffer)
        hOverlayTarget = hNativeResolutionOutput;

        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_colourTexture", hSource, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOverlayTarget, GraphBuilder::LoadOp_DontCare));
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        builder.AddPass("upscale to native", setup);

        subPassIndex++;
    }

    // default overlay
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOverlayTarget, GraphBuilder::LoadOp_Load));
        setup.m_callbackID = Callback_Overlay;
        setup.m_enabledFlagPtr = &m_needsZBufferConvertInv;
        builder.AddPass("debug overlay default", setup);
        m_overlaySubPassIndexDefault = subPassIndex; subPassIndex++;
    }

    // overlay for zbuffer texture
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddInput(GraphBuilder2::PassSetup::InputRef("g_dummyInput", hLinearisedZBuffer, ShaderType_Frag));
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOverlayTarget, GraphBuilder::LoadOp_Load));
        setup.m_callbackID = Callback_Overlay;
        setup.m_enabledFlagPtr = &m_needsZBufferConvert;
        builder.AddPass("debug overlay zbuffer", setup);
        m_overlaySubPassIndexZBuffer = subPassIndex; subPassIndex++;
    }

    // clunky pass so we only have a single result
    {
        GraphBuilder2::PassSetup setup(builder);
        setup.AddOutput(GraphBuilder2::PassSetup::OutputRef(hOverlayTarget, GraphBuilder::LoadOp_Load));
        setup.m_callbackID = Callback_NoOp;
        setup.m_isResult = true;
        builder.AddPass("noop", setup);
        subPassIndex++;
    }

    return true;
#else
    return false;
#endif
}

#ifndef GRAPH_BUILDER_DISABLE_LEGACY
void DebugGraphNode::GatherPassSetups(const TemplateData& templateData, std::vector<GraphBuilder::PassSetup>& passSetups)
{
    const char* overlayTarget = GraphBuilder::PassSetup::AttachmentNameSource;

    int subPassIndex = 0;
    m_copyZBufferSubPassIndex = -1;
    m_overlaySubPassIndexDefault = -1;
    m_overlaySubPassIndexZBuffer = -1;

    {
        GraphBuilder::PassSetup setup(templateData, "copy if zbuffer");
        setup.AddColourOutput("debugpass_fixed_zbuffer");
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("DebugRenderDepth.hlsl"); // fka LineariseDepthPixel
        setup.SetEnabledFlagPtr(&m_needsZBufferConvert);
        passSetups.push_back(setup);

        m_copyZBufferSubPassIndex = subPassIndex; subPassIndex++;
    }

    {
        GraphBuilder::PassSetup setup(templateData, "debug with depthtest");
        setup.AddColourOutput(GraphBuilder::PassSetup::AttachmentNameSource, BlendMode_None, GraphBuilder::LoadOp_Load);
        setup.AddDepthOutput(GraphBuilder::PassSetup::AttachmentNameDepth);
        setup.SetRenderCallback(Callback_DepthTest);
        passSetups.push_back(setup);
        subPassIndex++;
    }

    unsigned int downscale = Device::Get()->GetDownscale();
    if (downscale)
    {
        // HACK: because we SetSize(), technically all subsequent renders to this target will 
        // have the wrong TemplateData.m_width/height - see comment in Graph::Attach_AddNode().
        // in practice, only our overlay pass and copy remain and they don't read them.
        // TODO: at a push i think it might be possible to use target the backbuffer here
        //       and remove the final copy (i /think/ we could overlay render to the backbuffer)
        overlayTarget = "debugNativeResOutput";

        GraphBuilder::PassSetup setup(templateData, "upscale to native");
        setup.SetSize(templateData.m_width * downscale, templateData.m_height * downscale);
        setup.AddFragColourPassInput("g_colourTexture", GraphBuilder::PassSetup::AttachmentNameSource);
        setup.AddColourOutput(overlayTarget);
        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");
        passSetups.push_back(setup);
        subPassIndex++;
    }

    // default overlay
    {
        GraphBuilder::PassSetup setup(templateData, "debug overlay default");
        setup.AddColourOutput(overlayTarget, BlendMode_None, GraphBuilder::LoadOp_Load);
        setup.SetRenderCallback(Callback_Overlay);
        setup.SetEnabledFlagPtr(&m_needsZBufferConvertInv);
        passSetups.push_back(setup);
        m_overlaySubPassIndexDefault = subPassIndex; subPassIndex++;
    }

    // overlay for zbuffer texture
    {
        GraphBuilder::PassSetup setup(templateData, "debug overlay zbuffer");
        setup.AddFragColourPassInput("g_dummyInput", "debugpass_fixed_zbuffer");
        setup.AddColourOutput(overlayTarget, BlendMode_None, GraphBuilder::LoadOp_Load);
        setup.SetRenderCallback(Callback_Overlay);
        setup.SetEnabledFlagPtr(&m_needsZBufferConvert);
        passSetups.push_back(setup);
        m_overlaySubPassIndexZBuffer = subPassIndex; subPassIndex++;
    }

    // clunky pass so we only have a single result
    {
        GraphBuilder::PassSetup setup(templateData, "noop");
        setup.AddColourOutput(overlayTarget, BlendMode_None, GraphBuilder::LoadOp_Load);
        setup.SetRenderCallback(Callback_NoOp);
        setup.SetIsResult();
        passSetups.push_back(setup);
        subPassIndex++;
    }
}
#endif

void DebugGraphNode::Init(Device* device)
{
    m_texture = TextureManager::DEBUG_GetNext(nullptr);
    m_textureLayer = 0;

    DebugText::Init(device);
    DebugLocator::Init(device);
    DebugLine::Init(device);
    DebugSphere::Init(device);
    DebugBounds::Init(device);
    DebugQuad::Init(device);
}

void DebugGraphNode::Done(Device* device)
{
    DebugText::Done(device);
    DebugLocator::Done(device);
    DebugLine::Done(device);
    DebugSphere::Done(device);
    DebugBounds::Done(device);
    DebugQuad::Done(device);

    m_texture = nullptr;
}

void DebugGraphNode::SetBorders(int borderTop, int borderBot)
{
    int displayH = Device::Get()->GetUnscaledHeight();

    m_borderTop = (float)borderTop / (float)displayH;
    m_borderBot = (float)borderBot / (float)displayH;

    // range is -1 to 1
    m_borderBot *= 2.0f;
    m_borderTop *= 2.0f;
}

void DebugGraphNode::FrameReset()
{
    m_debugQueue->Reset();
}

void DebugGraphNode::SetStats(const FrameStats& frameStats, const glm::vec2& resolution)
{
    m_frameStats = frameStats;
    m_resolution = resolution;
}

void DebugGraphNode::SetPassTimings(const PassTimingVector& timings)
{
    const size_t historySize = 8;

    m_timings.clear();

    m_gpuTime = 0;
    for (const PassTiming& timing : timings)
        m_gpuTime += timing.time;

    for (const PassTiming& timing : timings)
    {
        uint32_t total = timing.time;
        uint32_t num = 1;

        for (const PassTimingVector& history : m_timingHistory)
        {
            for (const PassTiming& prevTiming : history)
            {
                if (prevTiming.name == timing.name)
                {
                    total += prevTiming.time;
                    num++;
                }
            }
        }

        total /= num;

        PassTiming newTiming;
        newTiming.name = timing.name;
        newTiming.time = total;
        m_timings.push_back(newTiming);
    }

    if (m_timingHistory.size() == historySize)
        m_timingHistory.erase(m_timingHistory.begin());
    m_timingHistory.push_back(timings);
}

// handle changing before we get anywhere near the rendering process.
// note: there is still a danger a detach/attach cycle can happen during Acquire
//       so we should still validate m_texture later
void DebugGraphNode::Update(const TemplateData& templateData)
{
    if (m_texture)
    {
        bool advance = false;

        // mouse check
        const Input::State& state = Input::GetState();
        glm::vec2 mouse(state.m_mouseHomX, state.m_mouseHomY);
        if (mouse.x >= m_buttonMin.x && mouse.x < m_buttonMax.x &&
            mouse.y >= m_buttonMin.y && mouse.y < m_buttonMax.y)
        {
            int currButtons = state.m_mouseButtons;
            int lastButtons = m_lastButtons;

            if ((currButtons & Input::State::MouseButtonL) && !(lastButtons & Input::State::MouseButtonL))
                advance = true;
            if ((currButtons & Input::State::MouseButtonR) && !(lastButtons & Input::State::MouseButtonR))
            {
                m_texture = TextureManager::DEBUG_GetNext(nullptr);
                advance = true;
            }

            m_lastButtons = state.m_mouseButtons;
        }

        // keyboard check
        if (Input::Pressed('X'))
            advance = true;

        // process
        if (advance)
            NextTexture();
    }

    m_needsZBufferConvert = (m_texture && m_texture->GetType() == Texture::DepthBuffer);
    m_needsZBufferConvertInv = !m_needsZBufferConvert;
}

void DebugGraphNode::GetAdditionalTransitions(const int subPassIndex, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& outputTextures, std::vector<AdditionalTransition>& additionalTransitions)
{
#ifdef DEBUG_RENDER_TEXTURE
    if (subPassIndex == m_copyZBufferSubPassIndex || subPassIndex == m_overlaySubPassIndexDefault || subPassIndex == m_overlaySubPassIndexZBuffer)
        ;
    else
        return;

    if (m_texture)
    {
        // we can't debug render textures which are an output of this pass (as they'd be an input and an output), so skip if it is
        {
            bool found;
            do
            {
                found = false; // should really learn how to use find :P
                for (Texture* texture : outputTextures)
                    if (m_texture == texture)
                        found = true;

                if (found)
                    NextTexture();
            } while (found);
        }
    
        // add the texture we want to render as a pass input, so the pass system transitions it for us
        {
            // except if it's already an input, which would be redundant
            bool found = false;
            for (Texture* texture : inputTextures)
                if (texture == m_texture)
                    found = false;

            if (!found)
            {
                TextureViewData viewData;
                viewData.m_layerIndex = m_textureLayer;
                viewData.m_mipIndex = TextureViewData::AllMips;

                AdditionalTransition transition(m_texture, &viewData);
                if (subPassIndex == m_copyZBufferSubPassIndex && m_texture->GetType() == Texture::DepthBuffer)
                {
                    // specifying a sampler hints that Graph should create a material
                    // - "copy zbuffer" has no other mechanic of specifying varying inputs
                    // - DebugQuad creates/destroys materials itself per frame, so doesn't have the problem
                    transition.m_samplerName = "g_depthTexture";
                }
                additionalTransitions.push_back(transition);
            }
        }
    }
#endif
}

void DebugGraphNode::NextTexture()
{
#if 1 // multiple layer support
    ++m_textureLayer;
    if (m_textureLayer >= (int)m_texture->GetNumLayers())
    {
        m_texture = TextureManager::DEBUG_GetNext(m_texture);
        m_textureLayer = 0;
    }
#else
    m_texture = TextureManager::DEBUG_GetNext(m_texture);
#endif
}

// called when the View which contains us (often part of a SceneGraphNode) begins
void DebugGraphNode::BeginView(Device* device)
{
    //
    DebugText::BeginView();
    DebugLocator::BeginView();
    DebugLine::BeginView();
    DebugSphere::BeginView();
    DebugBounds::BeginView();
    DebugQuad::BeginView();

    // debugs
#if 0
    DebugSphere::Queue(glm::vec3(0), 1.0f, true);
    Bounds bounds;
    bounds.Set(glm::vec3(-0.5f), glm::vec3(0.5f));
    DebugBounds::Queue(bounds, glm::identity_matrix(), true);
    float radius = bounds.CalcRadius();
#endif

    //
    float total = m_frameStats.Total();

#ifdef DEBUG_PASS_TIME_SMOOTHING
    m_engineTime.Update(m_frameStats.engineTime);
    m_acquireTime.Update(m_frameStats.acquireTime);
    m_presentTime.Update(m_frameStats.presentTime);
    m_osTime.Update(m_frameStats.osTime);
    m_totalTime.Update(total);

    m_fillTilesTime.Update(m_frameStats.fillTilesTime);
    m_gatherTime.Update(m_frameStats.gatherTime);
#endif

    sprintf(m_statusText, "CPU Me:%5.02f A:%5.02f P:%5.02f OS:%5.02f %5.02fms\nGPU %.02fms FPS %6.02f (%dx%d) Vertices:%d\n- (FillTiles:%5.02f Gather:%5.02f)",
#ifdef DEBUG_PASS_TIME_SMOOTHING
        m_engineTime.Get() * 1000.0f,
        m_acquireTime.Get() * 1000.0f,
        m_presentTime.Get() * 1000.0f,
        m_osTime.Get() * 1000.0f,
        m_totalTime.Get() * 1000.0f,
        m_gpuTime / 1000.0f, // TODO: this seems to be in usec, everything else is in seconds
        1.0f / m_totalTime.Get(),
        (int)m_resolution.x,
        (int)m_resolution.y,
        m_frameStats.numVerticesDrawn,
        m_fillTilesTime.Get() * 1000.0f,
        m_gatherTime.Get() * 1000.0f
#else
        m_frameStats.engineTime * 1000.0f,
        m_frameStats.acquireTime * 1000.0f,
        m_frameStats.presentTime * 1000.0f,
        m_frameStats.osTime * 1000.0f,
        total * 1000.0f,
        m_gpuTime / 1000.0f, // TODO: this seems to be in usec, everything else is in seconds
        1.0f / total,
        (int)m_resolution.x,
        (int)m_resolution.y,
        m_frameStats.fillTilesTime * 1000.0f,
        m_frameStats.gatherTime * 1000.0f
#endif
        );
    //Log("%s\n", m_statusText);
    DebugText::Queue2D(m_statusText, glm::vec3(-1.0f, -0.95f + m_borderBot, 0), glm::vec4(1, 1, 1, 1));

    //
#if 0
    float fontHeightPixels = 8.0f;
    float fontHeight = (fontHeightPixels * 2.0f) / (float)device->GetHeight(); // font isn't a fixed size regardless of resolution, so this doesn't work
#else
    float fontHeight = DebugText::GetFontHeight();
#endif

    float x = 0.9f;
    float y = 0.4f;

    for (const PassTiming& timing : m_timings)
    {
        char buf[64];
        sprintf(buf, "%s:%5d", timing.name, timing.time);

        DebugText::Queue2D(buf, glm::vec3(x, y, 0), glm::vec4(1, 1, 1, 1), DebugText::Align_Right);

        y -= fontHeight;
    }

    m_beginViewCalled = true;
}

void DebugGraphNode::SetCamera(Camera* camera)
{
    DebugText::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());
}

// called at start of Pass
void DebugGraphNode::Begin(Device* device)
{
    // HACK: PreRender() gets called per subpass, but isn't told the subpass index, so we have to hack something in << we should get the callbackid
    // it's also a bit weird that Render() gets a full 'RenderData
    device->EnablePerDrawVertexCounting(false);
}

// SubPass PreRender
void DebugGraphNode::PreRenderSubPass(Device* device, const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& tempTextures, const int callbackID)
{
    if (callbackID != Callback_Overlay)
        return;

    // basic validation check
    m_texture = TextureManager::DEBUG_ValidateTexture(m_texture);

#ifdef DEBUG_RENDER_TEXTURE
    // if we have a texture, show it
    if (m_texture)
    {
        Texture* drawTexture = m_texture;
        int textureLayer = m_textureLayer;
        if (m_texture->GetType() == Texture::DepthBuffer)
        {
            drawTexture = inputTextures[0];
            textureLayer = 0;
        }

        #if 0
        float sizeY = 0.5f;
        glm::vec2 size(sizeY / device->GetAspect(), sizeY);
        #else
        float sizeX = 0.25f;
        glm::vec2 size(sizeX, sizeX * device->GetAspect());
        #endif
        glm::vec2 offset(-1.0f + (size.x), 1.0f - (size.y + m_borderTop));
        //float offset = -1.0f + (textureSize / 2.0f);
        DebugQuad::Queue(drawTexture, glm::vec2(offset), size, textureLayer);

        m_buttonMin = offset - size;
        m_buttonMax = offset + size;

        char suffix[256] = { 0 };
        if (m_texture->GetNumLayers() > 1)
            sprintf(suffix, " layer %d", m_textureLayer);

        char buf[256];
        sprintf(buf, "%s%s (%dx%d)", m_texture->GetName().c_str(), suffix, m_texture->GetWidth(), m_texture->GetHeight());

        DebugText::Queue2D(buf, glm::vec3(-1.0f, 1.0f - (size.y*2.0f + DebugText::GetFontHeight() + m_borderTop), 0), glm::vec4(1, 1, 1, 1));
    }

    // some clunky flow control for DebugQuad
    DebugQuad::PreRender(device);
#endif
}

void DebugGraphNode::RenderDebugQueue()
{
    // flush out the debug queue (note: just handing over the vertex/index buffers would be way faster, later)
    glm::vec3* vertices = m_debugQueue->m_vertices;
    int* indices = m_debugQueue->m_indices;
    for (int i = 0; i < m_debugQueue->m_numIndices; i += 2, indices += 2)
    {
        const glm::vec3& p1 = vertices[indices[0]];
        const glm::vec3& p2 = vertices[indices[1]];
        DebugLine::Queue3D(p1, p2);
    }

    glm::vec4* sphere = m_debugQueue->m_spheres;
    for (int i = 0; i < m_debugQueue->m_numSpheres; ++i, sphere++)
        DebugSphere::Queue(*sphere, sphere->w, true);
}

// SubPass callback
void DebugGraphNode::RenderSubPass(Device* device, const RenderData& renderData)
{
    assertm(m_beginViewCalled, "DebugGraphNode didn't receive a Beginview() call");

    switch (renderData.m_callbackID)
    {
    case Callback_DepthTest:
        RenderDebugQueue();

        DebugLocator::RenderAll(device);
        DebugLine::RenderAll(device);
        DebugSphere::RenderAll(device);
        DebugBounds::RenderAll(device);
        break;

    case Callback_Overlay:
        // anything we want at full resolution, which doesn't depth test goes here
        DebugText::RenderAll(device);
        DebugQuad::RenderAll(device);
        break;
    }
}

// called at end of Pass
void DebugGraphNode::End(Device* device)
{
    DebugQuad::PostRender(device);
    device->EnablePerDrawVertexCounting(true);
}
