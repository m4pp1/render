#include "stdafx.h"
#include "Renderer/PostProcess/Effect/DebugPostProcess.h"
#include "Renderer/DebugUtil/Text.h"
#include "Renderer/DebugUtil/Locators.h"
#include "Renderer/DebugUtil/Line.h"
#include "Renderer/DebugUtil/Sphere.h"
#include "RenderAPI/Core/Camera/Camera.h"

void DebugPostProcess::Init(Device* device)
{
    Text::Init(device);
    //Locators::Init(device);
    Line::Init(device);
    //Sphere::Init(device);
}

void DebugPostProcess::Done(Device* device)
{
    Text::Done();
    //Sphere::Done();
    Line::Done();
    //Locators::Done();
}

void DebugPostProcess::BeginView(Device* device)
{
    Text::BeginView();
    Line::BeginView();
    //Locators::BeginView();
    //Sphere::BeginView();
}

void DebugPostProcess::SetCamera(Camera* camera)
{
    Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());
}

void DebugPostProcess::Render(Device* device, Material* material, const int callbackID)
{
#if 0
    DirectX::XMMATRIX matrix = DirectX::XMMatrixTranslationFromVector(sceneCentre);
    Locators::Queue(matrix);
#endif

    //Sphere::Queue(sceneCentre, 20.0f, true); // test sphere

    CameraInput::DebugRender(device);

    // moved from void Device::DebugRender()

    // TODO: possibly SetRenderTargets() should ALWAYS do this?
    device->ClearShaderResources();

    /* explicitly set back buffer and depth stencil
    Texture* mrt[] = { m_backBuffer };
    SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_mainDepthStencilTexture); << corrupts value set in Pass */

    //PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

    Line::RenderAll();
    //Locators::RenderAll();
    Text::RenderAll();

    //device->PushRasteriserState(m_wireframeRasteriserState);
    //Sphere::RenderAll();
    //device->PopRasteriserState();

    //PopDepthStencilState();
}
