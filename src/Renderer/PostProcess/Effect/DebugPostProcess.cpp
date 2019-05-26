#include "stdafx.h"
#include "Renderer/PostProcess/Effect/DebugPostProcess.h"
#include "Renderer/DebugUtil/DebugText.h"
#include "Renderer/DebugUtil/DebugLocator.h"
#include "Renderer/DebugUtil/DebugLine.h"
#include "Renderer/DebugUtil/DebugSphere.h"
#include "Renderer/DebugUtil/DebugBounds.h"
#include "RenderAPI/Core/Camera/Camera.h"

void DebugPostProcess::Init(Device* device)
{
    DebugText::Init(device);
    DebugLocator::Init(device);
    DebugLine::Init(device);
    DebugSphere::Init(device);
    DebugBounds::Init(device);
}

void DebugPostProcess::Done(Device* device)
{
    DebugText::Done();
    DebugLocator::Done();
    DebugLine::Done();
    DebugSphere::Done();
    DebugBounds::Done();
}

void DebugPostProcess::BeginView(Device* device)
{
    DebugText::BeginView();
    DebugLocator::BeginView();
    DebugLine::BeginView();
    DebugSphere::BeginView();
    DebugBounds::BeginView();
}

void DebugPostProcess::SetCamera(Camera* camera)
{
    DebugText::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());
}

void DebugPostProcess::Render(Device* device, Material* material, const int callbackID)
{
#if 0
    DirectX::XMVECTOR sceneCentre = DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0)); // it's faff to pass this from render.cpp

    DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(sceneCentre);
    Locators::Queue(matrix);

    Sphere::Queue(sceneCentre, 20.0f, true); // test sphere
#endif

    CameraInput::DebugRender(device);

    // moved from void Device::DebugRender()

    // TODO: possibly SetRenderTargets() should ALWAYS do this?
    device->ClearShaderResources();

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
