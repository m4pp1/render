#include "stdafx.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "Renderer/DebugUtil/DebugQuad.h"
#include "RenderAPI/Core/Camera/Frustum.h"
#include "RenderAPI/Core/Camera/ShadowParams.h"
#include "RenderAPI/Core/DebugUtil/DebugQueue.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "Maths/Bounds.h"
#include "System/Input.h"
#include "System/Log.h"

#define USE_RENDER_PASS_FOR_INPUT // works with a filthy hack caveat

#define DEBUG_RENDER_TEXTURE

#define DEBUG_PASS_TIME_SMOOTHING

DebugPass::DebugPass()
    : Pass("debug")
    , m_beginViewCalled(false)
    , m_lastButtons(0)
    , m_debugQueue(new DebugQueue)
    , m_captureToQueue(true)
    , m_hasShadowCamera(false)
    , m_renderFrustum(true)
    , m_captureFrustum(true)
{
    RegisterBool("PostProc.debug.Render frustum", m_renderFrustum);
    RegisterCallback("PostProc.debug.Capture frustum", ECallback_Capture);
}

DebugPass::~DebugPass()
{
    delete m_debugQueue;
}

void DebugPass::Init(Device* device)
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

void DebugPass::FrameReset()
{
    //if (Input::Pressed('1'))
    //{
    //    m_captureToQueue = true;
    //    m_debugQueue->SetCapturing(true);
    //}

    m_debugQueue->Reset();
}

void DebugPass::FrameEnd()
{
    //if (m_captureToQueue)
    //{
    //    m_debugQueue->SetCapturing(false);
    //    m_captureToQueue = false;
    //}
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
void DebugPass::Update(const TemplateData& templateData)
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
}

void DebugPass::GetAdditionalTransitions(const std::vector<Texture*>& inputTextures, const std::vector<Texture*>& outputTextures, std::vector<AdditionalTransition>& additionalTransitions)
{
#ifdef DEBUG_RENDER_TEXTURE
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

                additionalTransitions.push_back(AdditionalTransition(m_texture, &viewData));
            }
        }
    }
#endif
}

void DebugPass::NextTexture()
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
    DebugText::Queue2D(m_statusText, glm::vec3(-1.0f, -0.95f, 0), glm::vec4(1, 1, 1, 1));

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

void DebugPass::TweakEventRaised(int id)
{
    switch (id)
    {
    case ECallback_Capture:
        m_captureFrustum = true;
        break;
    }
}

void DebugPass::SetCamera(Camera* camera)
{
    DebugText::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());

    if (m_hit)
        DebugSphere::Queue(m_hitPos, 1.0f, true);

/*
    if (m_renderFrustum)
    {
        static Frustum::Points frustumPoints;

        if (Input::Pressed('1'))
            m_captureFrustum = true;

        if (m_lightCamera)
        {
            camera = m_lightCamera;
            //m_captureFrustum = true;
        }

        if (m_captureFrustum)
        {
            // this only uses the view matrix, so misses the clipping in the projection
            ShadowParams shadowParams = Device::Get()->GetShadowParams();
            Frustum::CalculatePointsParams frustumParams;
#if 0
            frustumParams.useLegacy = false;
#else // legacy doesn't make much sense, because we're using the light camera, which is ortho, so doesn't even have a fov
            frustumParams.useLegacy = true;
            frustumParams.legacyNearClip = shadowParams.m_cpp.orthoZNear;
            frustumParams.legacyFarClip = shadowParams.m_hlsl.cascadeDistances[0]; // i've kludged [0] into ShadowCasterSceneRendererRenderPass::ReConfigure(), so replicate here
#endif

            Frustum::CalculatePoints(*camera, frustumParams, frustumPoints);

            m_captureFrustum = false;
        }

#if 0 // sanity test ;)
        glm::vec3 size(10, 10, 10);
        frustumPoints.frustumPoints[0] = glm::vec3(-size.x, -size.y, -size.z);
        frustumPoints.frustumPoints[1] = glm::vec3(size.x, -size.y, -size.z);
        frustumPoints.frustumPoints[2] = glm::vec3(-size.x, size.y, -size.z);
        frustumPoints.frustumPoints[3] = glm::vec3(size.x, size.y, -size.z);

        frustumPoints.frustumPoints[4] = glm::vec3(-size.x, -size.y, size.z);
        frustumPoints.frustumPoints[5] = glm::vec3(size.x, -size.y, size.z);
        frustumPoints.frustumPoints[6] = glm::vec3(-size.x, size.y, size.z);
        frustumPoints.frustumPoints[7] = glm::vec3(size.x, size.y, size.z);
#endif

#if 0
        // near
        DebugLine::Queue3D(frustumPoints.points[0], frustumPoints.points[1]);
        DebugLine::Queue3D(frustumPoints.points[1], frustumPoints.points[3]);
        DebugLine::Queue3D(frustumPoints.points[3], frustumPoints.points[2]);
        DebugLine::Queue3D(frustumPoints.points[2], frustumPoints.points[0]);

        // far
        DebugLine::Queue3D(frustumPoints.points[4], frustumPoints.points[5]);
        DebugLine::Queue3D(frustumPoints.points[5], frustumPoints.points[7]);
        DebugLine::Queue3D(frustumPoints.points[7], frustumPoints.points[6]);
        DebugLine::Queue3D(frustumPoints.points[6], frustumPoints.points[4]);

        // connecting
        DebugLine::Queue3D(frustumPoints.points[0], frustumPoints.points[4]);
        DebugLine::Queue3D(frustumPoints.points[1], frustumPoints.points[5]);
        DebugLine::Queue3D(frustumPoints.points[2], frustumPoints.points[6]);
        DebugLine::Queue3D(frustumPoints.points[3], frustumPoints.points[7]);
#elif 0
        m_debugQueue->AddCube(frustumPoints.points);
#endif

#if 0
        // some reference points
        DebugSphere::Queue(frustumPoints.points[3], 0.005f, true); // top left near
        DebugSphere::Queue(frustumPoints.points[0], 0.010f, true); // bottom right near
#endif

#if 0 // more sanity tests
        DebugLocator::Queue(glm::translate(glm::vec3(0, 0, 0)));
        DebugLocator::Queue(glm::translate(glm::vec3(0, 0, 1)));
#endif
    }
*/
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
        DebugQuad::Queue(m_texture, glm::vec2(offset), size, m_textureLayer);

        m_buttonMin = offset - size;
        m_buttonMax = offset + size;

        char suffix[256] = { 0 };
        if (m_texture->GetNumLayers() > 1)
            sprintf(suffix, " layer %d", m_textureLayer);

        char buf[256];
        sprintf(buf, "%s%s (%dx%d)", m_texture->GetName().c_str(), suffix, m_texture->GetWidth(), m_texture->GetHeight());

        DebugText::Queue2D(buf, glm::vec3(-1.0f, 1.0f - (size.y*2.0f + DebugText::GetFontHeight()), 0), glm::vec4(1, 1, 1, 1));
    }

    // some clunky flow control for DebugQuad
    DebugQuad::PreRender(device);
#endif

    if (m_hasShadowCamera)
    {
        DebugLocator::Queue(m_shadowCameraMatrix);
        DebugText::Queue3D("ShadowCamera", m_shadowCameraMatrix[3], glm::vec4(1, 0, 0, 1));
    }
}

// SubPass callback
void DebugPass::Render(Device* device, const RenderData& renderData)
{
    assertm(m_beginViewCalled, "DebugPass didn't receive a Beginview() call");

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
    FrameEnd();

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
    DebugQuad::PostRender(device);
}
