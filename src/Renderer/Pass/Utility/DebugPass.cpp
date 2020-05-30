#include "stdafx.h"
#include "Renderer/Pass/Utility/DebugPass.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "Maths/Bounds.h"

void DebugPass::Init(Device* device)
{
    DebugText::Init(device);
    DebugLocator::Init(device);
    DebugLine::Init(device);
    DebugSphere::Init(device);
    DebugBounds::Init(device);
}

void DebugPass::Done(Device* device)
{
    DebugText::Done();
    DebugLocator::Done();
    DebugLine::Done();
    DebugSphere::Done();
    DebugBounds::Done();
}

void DebugPass::SetStats(float updateTime, float lastPresentTime)
{
    m_updateTime = updateTime;
    m_renderTime = 0;
    m_lastPresentTime = lastPresentTime;
}

void DebugPass::SetPassTimings(const PassTimingVector& timings)
{
    const size_t historySize = 8;

    m_timings.clear();

    m_renderTime = 0;
    for (const PassTiming& timing : timings)
        m_renderTime += timing.time;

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

void DebugPass::BeginView(Device* device)
{
    DebugText::BeginView();
    DebugLocator::BeginView();
    DebugLine::BeginView();
    DebugSphere::BeginView();
    DebugBounds::BeginView();

    /*
    DebugSphere::Queue(DirectX::XMFLOAT3(0, 0, 0), 1.0f, true);
    Bounds bounds;
    bounds.Set(glm::vec3(-0.5f), glm::vec3(0.5f));
    DebugBounds::Queue(bounds, DirectX::XMMatrixIdentity(), true);
    float radius = bounds.CalcRadius();
    */

    sprintf_s(m_statusText, "Update: %.02f fps (%.02f ms) Render: %.02f, Present: %d ms", 1.0f / m_updateTime, m_updateTime * 1000.0f, m_renderTime / 1000.0f, (int)(m_lastPresentTime * 1000.0f));
    DebugText::Render2D(m_statusText, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));

#if 0
    float fontHeightPixels = 8.0f;
    float fontHeight = (fontHeightPixels * 2.0f) / (float)device->GetHeight(); // font isn't a fixed size regardless of resolution, so this doesn't work
#else
    static float fontHeight = 0.025f;
#endif

    float x = 0.6f;
    float y = 0.4f;

    for (const PassTiming& timing : m_timings)
    {
        char buf[64];
        sprintf_s(buf, "%20s %d", timing.name, timing.time);

        DebugText::Render2D(buf, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(x, y, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));

        y -= fontHeight;
    }
}

void DebugPass::SetCamera(Camera* camera)
{
    DebugText::SetViewMatrix((DirectX::XMMATRIX&)camera->GetViewMatrix(), (DirectX::XMMATRIX&)camera->GetProjMatrix());
}

void DebugPass::Render(Device* device, const RenderData& renderData)
{
#if 0
    DirectX::XMVECTOR sceneCentre = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0)); // it's faff to pass this from render.cpp

    DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(sceneCentre);
    Locators::Queue(matrix);

    Sphere::Queue(sceneCentre, 20.0f, true); // test sphere
#endif

    CameraInput::DebugRender(device);

    // moved from void Device::DebugRender()

    /* explicitly set back buffer and depth stencil
    Texture* mrt[] = { m_backBuffer };
    SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_mainDepthStencilTexture); << corrupts value set in Pass */

    //PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

    DebugLocator::RenderAll();
    DebugText::RenderAll();
    DebugLine::RenderAll();

    //device->PushRasteriserState(m_wireframeRasteriserState);
    DebugSphere::RenderAll();
    //device->PopRasteriserState();

    DebugBounds::RenderAll();

    //PopDepthStencilState();
}
