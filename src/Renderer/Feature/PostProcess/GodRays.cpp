/*
 * Crepuscular rays shader
 * based on https://medium.com/community-play-3d/god-rays-whats-that-5a67f26aeac2#.fjjt6yrhc
 * which in turn is based upon http://http.developer.nvidia.com/GPUGems3/gpugems3_ch13.html
 *
 * uses existing stencil buffer for occlusion
 */

#include "stdafx.h"
#include "Renderer/Feature/PostProcess/GodRays.h"

#include "Renderer/Feature/FullScreenEffect.h"
#include "RenderAPI/Base/Texture/TextureSampler.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/Buffer/ConstantBuffer.h"
#include "RenderAPI/Base/State/DepthStencilState.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Device.h"

#include "RenderAPI/Base/Shader/ShaderCodeSetup.h"
#include "RenderAPI/Base/Shader/ShaderCode.h"
#include "RenderAPI/Base/Shader/VertexShader.h"
#include "RenderAPI/Base/Shader/PixelShader.h"
#include "RenderAPI/Base/Buffer/VertexLayoutSetup.h"
#include "RenderAPI/Base/Buffer/VertexLayout.h"
#include "RenderAPI/Base/Buffer/VertexBuffer.h"

GodRays::GodRays(Device* device, Texture* depthStencilBuffer)
    : m_depthStencilBuffer(depthStencilBuffer)
    , m_sunGlareScale(0.1f)
{
    std::vector<std::string> defines;
    m_buildOcclusionEffect = new FullScreenEffect(device, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);
    m_applyEffect = new FullScreenEffect(device, "GenericUVVertex.hlsl", "GodRaysPixel.hlsl", defines);

    m_pixelConstantBuffer = device->CreateConstantBuffer(ResourceName("GodRaysPCB"), NULL, sizeof(PixelConstantBufferData), true);

    TextureSamplerSetup samplerSetup;
    samplerSetup.m_uAddressing = TextureSamplerSetup::Addressing_Clamp;
    samplerSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
    m_textureSampler = device->CreateTextureSampler(samplerSetup, 1);

    DepthStencilStateSetup dssSetup;
    dssSetup.m_depthTest = dssSetup.m_depthWrite = false;
    dssSetup.m_stencilTest = true;
    m_buildOcclusionDepthStencilState = device->CreateDepthStencilState(ResourceName("GodRayBuildOcclusionDSS"), dssSetup);

    m_occlusionTarget = device->CreateRenderTarget(ResourceName("GodRaysTemp"), device->GetWidth(), device->GetHeight(), 1, DeviceRenderTargetFormat_ARGB_U8);

    TextureSetup glowTextureSetup;
    glowTextureSetup.Init("Glow.png");
    m_glowSprite = TextureManager::Load(glowTextureSetup);

    m_cbCopy.m_exposure = 0.2f;
    m_cbCopy.m_colour = DirectX::XMFLOAT3(1.0f, 0.8f, 0);

    RebuildPixelConstantBuffer();

    RegisterRangedFloat("PostProc.GodRays.SunGlareScale", m_sunGlareScale, 0, 1);
    RegisterRangedFloat("PostProc.GodRays.Exposure", m_cbCopy.m_exposure, 0, 1);
    RegisterRangedFloat3("PostProc.GodRays.Colour", m_cbCopy.m_colour, TweakClass::AxisType_RGB, 0, 1);
}

GodRays::~GodRays()
{
    TextureManager::Free(m_glowSprite);

    delete m_textureSampler;
    TextureManager::Free(m_occlusionTarget);

    delete m_pixelConstantBuffer;

    delete m_applyEffect;
    delete m_buildOcclusionEffect;

    delete m_buildOcclusionDepthStencilState;
}

void GodRays::SetSunPosition(const DirectX::XMFLOAT3& sunPosition, float sunRadius)
{
    m_sunPosition = sunPosition;
    m_sunRadius = sunRadius;
}

bool GodRays::ShouldBeRendered(Device* device) const
{
    // check it's in front of us (tbh, this could be dot product, testing against fov and it'd be much better)
    // atm it's just serving as a proof of concept for overridable ShouldBeRendered()
    DirectX::XMVECTOR sunVec = DirectX::XMLoadFloat3(&m_sunPosition);
    sunVec = DirectX::XMVector3TransformCoord(sunVec, device->GetCamera()->GetViewMatrix());
    bool enabled = (DirectX::XMVectorGetZ(sunVec) > 0);

    return enabled && PostProcess::ShouldBeRendered(device);
}

void GodRays::Render(Device* device, Texture* in, Texture* out)
{
    ScopedDebugEvent ev(device, "GodRays");

    Camera* camera = device->GetCamera();
    const DirectX::XMMATRIX& viewMatrix = camera->GetViewMatrix();
    const DirectX::XMMATRIX& perspMatrix = camera->GetProjMatrix();
    DirectX::XMMATRIX viewPerspMatrix = viewMatrix * perspMatrix;

    BuildOcclusionTexture(device, in, viewPerspMatrix);
    ApplyGlow(device, in, out, viewPerspMatrix);
}

void GodRays::BuildOcclusionTexture(Device* device, Texture* in, DirectX::XMMATRIX viewPerspMatrix)
{
    ScopedDebugEvent ev(device, "BuildOcclusionTexture");

    // clear it
    float clear[4] = { 0, 0, 0, 1 };
    device->ClearRenderTarget(m_occlusionTarget, clear);

    // setup billboard render
    VertexBuffer* vb = m_buildOcclusionEffect->GetVertexBuffer();
    FullScreenEffect::QuadVertex* vertices = (FullScreenEffect::QuadVertex*)device->Map(vb);

    // tbh, we should probably have Device::RenderBillboard(Texture* texure, float scale)
    DirectX::XMVECTOR sunVec = DirectX::XMLoadFloat3(&m_sunPosition);
    float ar = device->GetCamera()->GetAspect();
    for (unsigned int i = 0; i < 4; ++i)
    {
        DirectX::XMFLOAT2 offset = FullScreenEffect::s_quadVertexBuffer[i].m_position;

        offset.x *= m_sunGlareScale;
        offset.y *= m_sunGlareScale;

        offset.y *= ar;

        DirectX::XMVECTOR vecOffset = DirectX::XMLoadFloat2(&offset);
        DirectX::XMVECTOR vec = DirectX::XMVector3TransformCoord(sunVec, viewPerspMatrix);
        vec = DirectX::XMVectorAdd(vec, vecOffset);

        DirectX::XMStoreFloat2(&vertices[i].m_position, vec);

        vertices[i].m_texCoord = FullScreenEffect::s_quadVertexBuffer[i].m_texCoord;
    }

    device->Unmap(vb);

    // render sphere where ((S & 0x80) == 0)
    device->PushDepthStencilState(m_buildOcclusionDepthStencilState, 0);

    {
        device->SetPixelShaderResource(2, NULL, NULL); // bodge for previous passes (TODO: remove me)

        Texture* mrt[] = { m_occlusionTarget };
        device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_depthStencilBuffer);

        device->SetPixelShaderResource(0, m_glowSprite, m_textureSampler);

        m_buildOcclusionEffect->Render(device);
    }

    device->PopDepthStencilState();
}

void GodRays::ApplyGlow(Device* device, Texture* in, Texture* out, DirectX::XMMATRIX viewPerspMatrix)
{
    // transform sun position to screen space
    DirectX::XMVECTOR sunVec = DirectX::XMLoadFloat3(&m_sunPosition);
    sunVec = DirectX::XMVector3TransformCoord(sunVec, viewPerspMatrix);

    // screen space -> uv space
    float x = DirectX::XMVectorGetX(sunVec);
    float y = DirectX::XMVectorGetY(sunVec);

    x = (x * 0.5f) + 0.5f;
    y = (y * 0.5f) + 0.5f;

    m_cbCopy.m_sunPositionScreen.x = x;
    m_cbCopy.m_sunPositionScreen.y = 1.0f - y;

    // copy over the vertex buffer
    PixelConstantBufferData* cb = (PixelConstantBufferData*)device->Map(m_pixelConstantBuffer);
    memcpy(cb, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_pixelConstantBuffer);

    // render the glow additively (along with the supplied input texture) to the output buffer
    // this could be reworked into a simple additive pass once PostProcessStack supports that
    ScopedDebugEvent ev(device, "ApplyGlow");

    Texture* mrt[] = { out };
    device->SetRenderTargets(mrt, ARRAY_SIZE(mrt), NULL);

    device->SetPixelShaderResource(0, in, m_textureSampler);
    device->SetPixelShaderResource(1, m_occlusionTarget, m_textureSampler);

    device->SetPixelConstantBuffer(Device::PixelConstantBufferID_PostProcess, m_pixelConstantBuffer);

    m_applyEffect->Render(device);
}

void GodRays::RebuildPixelConstantBuffer()
{
    Device* device = Device::Get();

    PixelConstantBufferData* data = (PixelConstantBufferData*)device->Map(m_pixelConstantBuffer);
    memcpy(data, &m_cbCopy, sizeof(m_cbCopy));
    device->Unmap(m_pixelConstantBuffer);
}
