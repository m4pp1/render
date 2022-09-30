#include "stdafx.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Renderer/DebugUtil/DebugQuad.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "Maths/Bounds.h"
#include "System/Input.h"
#include "System/Log.h"

#define USE_RENDER_PASS_FOR_INPUT // works with a filthy hack caveat

#define DEBUG_RENDER_TEXTURE

#define DEBUG_PASS_TIME_SMOOTHING

void DebugPass::Init(Device* device)
{
    m_texture = TextureManager::DEBUG_GetNext(nullptr);

    DebugText::Init(device);
    DebugLocator::Init(device);
    DebugLine::Init(device);
    DebugSphere::Init(device);
    DebugBounds::Init(device);
    DebugQuad::Init(device);
}

void DebugPass::Done(Device* device)
{
    DebugText::Done(device);
    DebugLocator::Done(device);
    DebugLine::Done(device);
    DebugSphere::Done(device);
    DebugBounds::Done(device);
    DebugQuad::Done(device);

    m_texture = nullptr;
}

void DebugPass::SetStats(const FrameStats& frameStats, const glm::vec2& resolution)
{
    m_frameStats = frameStats;
    m_resolution = resolution;
}

void DebugPass::SetPassTimings(const PassTimingVector& timings)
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
void DebugPass::Update(const TemplateData& templateData, std::vector<AdditionalTransition>& additionalTransitions)
{
    if (m_texture)
    {
        static bool lastLButtonState;
        const Input::State& state = Input::GetState();
        bool currState = state.m_mouseButtons & Input::State::MouseButtonL;
        if (currState && !lastLButtonState)
        {
            glm::vec2 mouse(state.m_mouseHomX, state.m_mouseHomY);
            if (mouse.x >= m_buttonMin.x && mouse.x < m_buttonMax.x &&
                mouse.y >= m_buttonMin.y && mouse.y < m_buttonMax.y)
            {
                NextTexture();
            }
        }
        lastLButtonState = currState;

        if (Input::Pressed('X'))
            NextTexture();

//#ifdef USE_RENDER_PASS_FOR_INPUT
//        additionalTransitions.push_back(AdditionalTransition(m_texture));
//#endif
    }
}

void DebugPass::GetAdditionalTransitions(const std::vector<Texture*>& inputTextures, std::vector<AdditionalTransition>& additionalTransitions)
{
#ifdef DEBUG_RENDER_TEXTURE
    if (m_texture)
    {
        bool found = false;
        for (Texture* texture : inputTextures)
            if (texture == m_texture)
                found = false;

        if (!found)
            additionalTransitions.push_back(AdditionalTransition(m_texture));
    }
#endif
}

void DebugPass::NextTexture()
{
    m_texture = TextureManager::DEBUG_GetNext(m_texture);

#ifdef USE_RENDER_PASS_FOR_INPUT
    // terrible placeholder solution to 'our input is output' (with current set of enabled passes)
    while (m_texture->GetName() == "taa-history1" || m_texture->GetName() == "taa-history0")
        m_texture = TextureManager::DEBUG_GetNext(m_texture);
#endif
}

// called when the View which contains us (often part of a SceneRendererPass) begins
void DebugPass::BeginView(Device* device)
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

    sprintf(m_statusText, "CPU Me:%5.02f A:%5.02f P:%5.02f OS:%5.02f %5.02fms\nGPU %.02fms FPS %6.02f (%dx%d)\n- (FillTiles:%5.02f Gather:%5.02f)",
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
    DebugText::Render2D(m_statusText, glm::vec3(-1.0f, -0.95f, 0), glm::vec4(1, 1, 1, 1));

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

        DebugText::Render2D(buf, glm::vec3(x, y, 0), glm::vec4(1, 1, 1, 1), DebugText::Align_Right);

        y -= fontHeight;
    }

    m_beginViewCalled = true;
}

void DebugPass::SetCamera(Camera* camera)
{
    DebugText::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());
}

// called at start of Pass
void DebugPass::Begin(Device* device)
{
}

// SubPass PreRender
void DebugPass::PreRender(Device* device, const std::vector<Texture*>& inputTextures)
{
    // basic validation check
    m_texture = TextureManager::DEBUG_ValidateTexture(m_texture);

    // if our debug texture is one of our input textures we're going to have problems
    // where we fight the Pass systems transitions with anything we try to do
    // so simply avoid those textures for now
#ifdef USE_RENDER_PASS_FOR_INPUT
#else
   // this logic doesn't work any more because we are called after we've added to the pass
   // and yet back then, we don't know what our inputs are.
   // probably a reasonable shim is to support 'general' (input+output)
  
    if (m_texture->GetName() == "taa-history1")
        printf("plap\n");

    bool textureInvalid = false;
    for (Texture* texture : inputTextures)
        if (m_texture == texture)
            textureInvalid = true;

    if (textureInvalid)
        m_texture = TextureManager::DEBUG_GetNext(m_texture);
#endif

#ifdef DEBUG_RENDER_TEXTURE
    // if we have a texture, show it
    if (m_texture)
    {
        #if 0
        float sizeY = 0.5f;
        glm::vec2 size(sizeY / device->GetAspect(), sizeY);
        #else
        float sizeX = 0.25f;
        glm::vec2 size(sizeX, sizeX * device->GetAspect());
        #endif
        glm::vec2 offset(-1.0f + (size.x), 1.0f - (size.y));
        //float offset = -1.0f + (textureSize / 2.0f);
        DebugQuad::Queue(m_texture, glm::vec2(offset), size);

        m_buttonMin = offset - size;
        m_buttonMax = offset + size;

        char buf[256];
        sprintf(buf, "%s (%dx%d)", m_texture->GetName().c_str(), m_texture->GetWidth(), m_texture->GetHeight());
        DebugText::Render2D(buf, glm::vec3(-1.0f, 1.0f - (size.y*2.0f + DebugText::GetFontHeight()), 0), glm::vec4(1, 1, 1, 1));
    }

    // some clunky flow control for DebugQuad
#ifdef USE_RENDER_PASS_FOR_INPUT
    DebugQuad::PreRender(device, false);
#else
    DebugQuad::PreRender(device, true);
#endif
#endif
}

// SubPass callback
void DebugPass::Render(Device* device, const RenderData& renderData)
{
    assertm(m_beginViewCalled, "DebugPass didn't receive a Beginview() call");

    DebugLocator::RenderAll(device);
    DebugText::RenderAll(device);
    DebugLine::RenderAll(device);
    DebugSphere::RenderAll(device);
    DebugBounds::RenderAll(device);
    DebugQuad::RenderAll(device);
}

// called at end of Pass
void DebugPass::End(Device* device)
{
#ifdef USE_RENDER_PASS_FOR_INPUT
    DebugQuad::PostRender(device, false);
#else
    DebugQuad::PostRender(device, true);
#endif
}
