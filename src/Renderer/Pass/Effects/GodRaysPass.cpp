#include "stdafx.h"
#include "Renderer/Pass/Effects/GodRaysPass.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"

extern Pass::Vertex s_quadVertexBuffer[4]; // cheeky extern to SubPass.cpp

//#define GODRAYS_LEGACY

GodRaysPass::GodRaysPass() 
    : Pass("GodRays") 
    , m_sunGlareScale(0.1f)
{
    m_buildOcclusionVertexData.m_data = m_buildOcclusionVertices;

    m_maskUB.Init("cbEffect", &m_maskCB, sizeof(m_maskCB));

    m_glowCB.m_exposure = 0.2f;
    m_glowCB.m_colour = DirectX::XMFLOAT3(1.0f, 0.8f, 0);
    m_glowUB.Init("cbEffect", &m_glowCB, sizeof(m_glowCB));

    RegisterRangedFloat ("PostProc.GodRays.SunGlareScale",  m_sunGlareScale, 0, 1);
    RegisterRangedFloat ("PostProc.GodRays.Exposure",       m_glowCB.m_exposure, 0, 1);
    RegisterRangedFloat3("PostProc.GodRays.Colour",         m_glowCB.m_colour, TweakClass::AxisType_RGB, 0, 1);
}

void GodRaysPass::Begin(Device* device)
{
    Camera* camera = device->GetCamera();
    const DirectX::XMMATRIX& viewMatrix = (DirectX::XMMATRIX&)camera->GetViewMatrix();
    const DirectX::XMMATRIX& projMatrix = (DirectX::XMMATRIX&)camera->GetProjMatrix();
    DirectX::XMMATRIX viewProjMatrix = viewMatrix * projMatrix;

    UpdateOcclusionVertexBuffer(viewProjMatrix, camera->GetAspect());
    UpdateOcclusionConstantBuffer(device);
    UpdateGlowConstantBuffer(viewProjMatrix);
}

void GodRaysPass::UpdateOcclusionVertexBuffer(const DirectX::XMMATRIX& viewProj, const float cameraAspect)
{
    DirectX::XMVECTOR sunVec = DirectX::XMLoadFloat3(&m_sunPosition);
    for (unsigned int i = 0; i < 4; ++i)
    {
        DirectX::XMFLOAT3 offset = s_quadVertexBuffer[i].pos;
        Vertex& out = m_buildOcclusionVertices[i];

        offset.x *= m_sunGlareScale;
        offset.y *= m_sunGlareScale;

        offset.y *= cameraAspect;

        DirectX::XMVECTOR vecOffset = DirectX::XMLoadFloat3(&offset);
        DirectX::XMVECTOR vec = DirectX::XMVector3TransformCoord(sunVec, viewProj);
        vec = DirectX::XMVectorAdd(vec, vecOffset);

        DirectX::XMStoreFloat3(&out.pos, vec);

        out.uv = s_quadVertexBuffer[i].uv;
    }

    m_buildOcclusionVertexData.m_dirty = true;
}

void GodRaysPass::UpdateOcclusionConstantBuffer(Device* device)
{
    m_maskCB.m_screenSize.x = (float)device->GetWidth();
    m_maskCB.m_screenSize.y = (float)device->GetHeight();
    m_maskUB.m_dirty = true;
}

void GodRaysPass::UpdateGlowConstantBuffer(const DirectX::XMMATRIX& viewProj)
{
    // transform sun position to screen space
    DirectX::XMVECTOR sunVec = DirectX::XMLoadFloat3(&m_sunPosition);
    sunVec = DirectX::XMVector3TransformCoord(sunVec, viewProj);

    // screen space -> uv space
    float x = DirectX::XMVectorGetX(sunVec);
    float y = DirectX::XMVectorGetY(sunVec);

    x = (x * 0.5f) + 0.5f;
    y = (y * 0.5f) + 0.5f;

    m_glowCB.m_sunPositionScreen.x = x;
    m_glowCB.m_sunPositionScreen.y = 1.0f - y;
    m_glowUB.m_dirty = true;
}

void GodRaysPass::GatherSubPassSetups(const TemplateData& templateData, std::vector<SubPassSetup>& subPassSetups)
{
    const char* occlusionTextureName = "GodRaysOcclusion";
    const char* blendTextureName = "GodRaysBlend";
    unsigned int effectW = templateData.m_width / 2;
    unsigned int effectH = templateData.m_height / 2;

#ifdef GODRAYS_LEGACY
    // clear occlusion buffer, render the glow texture at sun glow size StencilTest_IfClear (ie. mask out scene geometry)
    {
        SubPassSetup setup(templateData, "godrays-build-occlusion");
        setup.AddFragFileInput("g_colourTexture", "Glow.png");
        setup.AddColourOutput(occlusionTextureName, BlendMode_None, DeviceRenderTargetFormat_R_U8_Linear); // TODO: could be single channel?
        setup.AddDepthOutput(SubPassSetup::AttachmentNameDepth);
        setup.SetOutputLoadOp(LoadOp_Clear);
        setup.SetOutputClearColour(DirectX::XMFLOAT4(0, 0, 0, 0));

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        setup.SetDynamicVertexData(&m_buildOcclusionVertexData);
        setup.SetDepthTest(false);
        setup.SetDepthWrite(false);
        setup.SetStencilTest(Pass::StencilTest_IfClear);
        subPassSetups.push_back(setup);
    }

    // use this texture as a mask and apply glow effect
    {
        SubPassSetup setup(templateData, "godrays-apply-glow");
        setup.AddFragColourPassInput("g_maskTexture", occlusionTextureName);
        setup.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_Add); // use 'clear before draw' to visualise in renderdoc

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(ShaderData("GodRaysPixel.hlsl", &m_glowUB));

        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
#else
    // clear occlusion buffer, render the glow texture at sun glow size StencilTest_IfClear (ie. mask out scene geometry)
    {
        SubPassSetup setup(templateData, "godrays-build-occlusion");
        setup.AddFragFileInput("g_colourTexture", "Glow.png");
        setup.AddFragStencilPassInput("g_maskTexture", SubPassSetup::AttachmentNameDepth);
        setup.AddColourOutput(occlusionTextureName, BlendMode_None, LoadOp_Clear, DeviceRenderTargetFormat_R_U8_Linear, &DirectX::XMFLOAT4(0, 0, 0, 0));
        setup.SetSize(effectW, effectH);

        setup.SetVertShader("GodRaysBuildOcclusionVertex.hlsl");
        setup.SetFragShader(FragShaderData("GodRaysBuildOcclusionPixel.hlsl", &m_maskUB));

        setup.SetDynamicVertexData(&m_buildOcclusionVertexData);
        subPassSetups.push_back(setup);
    }

    // use this texture as a mask and apply glow effect to another low resolution texture
    // tbh, we could probably make this a mono texture then multiply it by the sun colour in the final pass
    {
        SubPassSetup setup(templateData, "godrays-calc-glow");
        setup.AddFragColourPassInput("g_maskTexture", occlusionTextureName);
        setup.AddColourOutput(blendTextureName, BlendMode_None, LoadOp_DontCare, DeviceRenderTargetFormat_ARGB_U8);
        setup.SetSize(effectW, effectH);

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader(FragShaderData("GodRaysPixel.hlsl", &m_glowUB));

        subPassSetups.push_back(setup);
    }

    // now blend the low resolution texture to the full resolution source
    {
        SubPassSetup setup(templateData, "godrays-apply-glow");
        setup.AddFragColourPassInput("g_colourTexture", blendTextureName);
        setup.AddColourOutput(SubPassSetup::AttachmentNameSource, BlendMode_Add);

        setup.SetVertShader("CopyVertex.hlsl");
        setup.SetFragShader("CopyPixel.hlsl");

        setup.SetIsResult();
        subPassSetups.push_back(setup);
    }
#endif
}
