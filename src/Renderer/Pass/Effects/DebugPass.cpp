#include "stdafx.h"
#include "Renderer/Pass/Effects/DebugPass.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "RenderAPI/Core/Camera/Camera.h"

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

void DebugPass::SetStats(float updateTime, float renderTime, float lastPresentTime)
{
    sprintf_s(m_statusText, "Update: %.02f fps (%d ms) Render: %d, Present: %d ms", 1.0f / updateTime, (int)(updateTime * 1000.0f), (int)(renderTime / 1000.0f), (int)(lastPresentTime * 1000.0f));
}

void DebugPass::BeginView(Device* device)
{
    DebugText::BeginView();
    DebugLocator::BeginView();
    DebugLine::BeginView();
    DebugSphere::BeginView();
    DebugBounds::BeginView();

    DebugText::Render2D(m_statusText, DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(-1.0f, -1.0f, 0)), DirectX::XMFLOAT4(1, 1, 1, 1));
}

void DebugPass::SetCamera(Camera* camera)
{
    DebugText::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());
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
