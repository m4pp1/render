// functions from dx11 awaiting implementation (or deprecation)

#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "Renderer/Mesh/Mesh.h" // DEP_TODO: 
#include "Renderer/Feature/FullScreenEffect.h"
#include "Renderer/Mesh/UnitSphere.h" // DEP_TODO: 
#include "Renderer/Feature/DeferredLighting.h"
#include "Renderer/Feature/PostProcess/PostProcessStack.h"
#include "Renderer/Feature/PostProcess/AntiAlias.h"
#include "Renderer/Feature/PostProcess/Bloom.h"
#include "Renderer/Feature/PostProcess/ChromaticShift.h"
#include "Renderer/Feature/PostProcess/ToonShading.h"
#include "Renderer/Feature/PostProcess/ToonOutline.h"
#include "Renderer/Feature/PostProcess/ToneMap.h"
#include "Renderer/Feature/PostProcess/SSAO.h"
#include "Renderer/Feature/PostProcess/GodRays.h"
#include "System/Log.h"

// Tonemap's DYNAMIC_EXPOSURE doesn't work well in the viewer scene
void Device::HACK_SetToneMapLumContrib(float value)
{
    //m_toneMap->SetLumContrib(value);
}

void Device::HACK_EnableGodRays(bool value)
{
    //m_effectStack->SetPostProcessEnabled(m_godRays, value);
}

void Device::SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil, const bool readOnlyDepthStencil)
{
    /*
    ID3D11RenderTargetView* rtView[MaxRenderTargets] = { 0 };
    assert(numRenderTargets <= MaxRenderTargets);

    for (unsigned int i = 0; i < numRenderTargets; ++i)
    {
    Texture* renderTarget = renderTargets[i];

    if (renderTarget)
    {
    assert(renderTarget->GetType() == Texture::RenderTarget);
    DX11RenderTargetTexture* deviceTarget = (DX11RenderTargetTexture*)renderTarget;

    assert(deviceTarget);
    rtView[i] = deviceTarget->m_renderTargetView;
    }
    }

    ID3D11DepthStencilView* dsView = NULL;
    if (depthStencil)
    {
    DX11DepthStencilTexture* deviceDepthStencil = (DX11DepthStencilTexture*)depthStencil;

    assert(depthStencil->GetType() == Texture::DepthBuffer);
    dsView = readOnlyDepthStencil ? deviceDepthStencil->m_depthStencilViewReadOnly : deviceDepthStencil->m_depthStencilView;
    }

    InternalSetRenderTargets(MaxRenderTargets, &rtView[0], dsView);
    */
}

void Device::CreateNullCamera()
{
    /*
    Camera::PerspectiveVars nullPerspectiveVars;
    nullPerspectiveVars.m_aspect = GetAspect();
    m_nullCamera = new Camera;
    m_nullCamera->SetPerspectiveVars(nullPerspectiveVars);
    */
}

void Device::CreateFullScreenShaders()
{
    /*memset(m_fullScreenShader, 0, sizeof(m_fullScreenShader));

    std::vector<std::string> defines;
    m_fullScreenShader[FullScreenShader_Copy] = new FullScreenEffect(this, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);

    defines.push_back("COPY_RRR");
    m_fullScreenShader[FullScreenShader_CopyRRR] = new FullScreenEffect(this, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);

    defines.clear();
    m_fullScreenShader[FullScreenShader_LineariseDepth] = new FullScreenEffect(this, "CopyVertex.hlsl", "LineariseDepthPixel.hlsl", defines);*/
}

void Device::DestroyFullScreenShaders()
{
    /*for (unsigned int i = 0; i < num_FullScreenShader; ++i)
    {
    delete m_fullScreenShader[i];
    }*/
}

void Device::RenderFullScreenShader(FullScreenShader fullScreenShader)
{
    /*m_fullScreenShader[fullScreenShader]->Render(this);*/
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, RenderTargetFormat format)
{
    /*DXGI_FORMAT dxFormat;
    bool applySRGB = true;

    switch (format)
    {
    case RenderTargetFormat_BackBufferCompatible:
    {
    D3D11_RENDER_TARGET_VIEW_DESC desc;
    m_backBuffer->m_renderTargetView->GetDesc(&desc);

    dxFormat = desc.Format;
    }
    break;

    case RenderTargetFormat_ARGB_Float:
    #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
    dxFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;
    #else
    dxFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
    #endif
    break;

    case RenderTargetFormat_ARGB_U8:
    case RenderTargetFormat_ARGB_U8_Linear:
    dxFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    applySRGB = (format != RenderTargetFormat_ARGB_U8_Linear);
    break;

    case RenderTargetFormat_R_Float:
    #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
    dxFormat = DXGI_FORMAT_R32_FLOAT;
    #else
    dxFormat = DXGI_FORMAT_R16_FLOAT;
    #endif
    break;

    case RenderTargetFormat_R_U8_Linear:
    dxFormat = DXGI_FORMAT_R8_UNORM;
    applySRGB = false; // there is no non-linear (SRGB) version
    break;

    default:
    assert(0);
    break;
    }

    if (applySRGB)
    dxFormat = SRGBiseFormat(dxFormat);

    return InternalCreateRenderTarget(debugName, width, height, dxFormat);*/return NULL;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    /*
    // Texture (nb. compatible formats cribbed from http://www.gamedev.net/topic/604931-directx-11-depth-stencil/)
    D3D11_TEXTURE2D_DESC desc;
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R24G8_TYPELESS;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = 0;

    ID3D11Texture2D* dxDstTexture;
    HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
    assert(SUCCEEDED(hr));

    #ifdef DEBUG_USE_OBJECT_NAMES
    SetDebugObjectName(dxDstTexture, debugName.m_text);
    #endif

    // SRV
    D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
    srViewDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srViewDesc.TextureCube.MipLevels = desc.MipLevels;
    srViewDesc.TextureCube.MostDetailedMip = 0;

    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    hr = m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
    assert(SUCCEEDED(hr));

    // DSV
    D3D11_DEPTH_STENCIL_VIEW_DESC dsViewDesc;
    dsViewDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    dsViewDesc.Texture2D.MipSlice = 0;
    dsViewDesc.Flags = 0;

    ID3D11DepthStencilView* dxDepthStencilView = NULL;
    hr = m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilView);
    assert(SUCCEEDED(hr));

    // read only DSV (thanks MJP: https://www.gamedev.net/topic/589695-directx11-and-deferred-rendering/page-2#entry4747808)
    dsViewDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_DEPTH;
    ID3D11DepthStencilView* dxDepthStencilViewReadOnly = NULL;
    hr = m_device->CreateDepthStencilView(dxDstTexture, &dsViewDesc, &dxDepthStencilViewReadOnly);
    assert(SUCCEEDED(hr));

    //
    DX11DepthStencilTexture* deviceTexture = DX11DepthStencilTexture::Create(
    m_device, "DepthStencil",
    dxDstTexture,
    dxShaderResourceView,
    dxDepthStencilView, dxDepthStencilViewReadOnly,
    desc.Width, desc.Height,
    Texture::DepthBuffer);
    return deviceTexture;*/return NULL;
}

BlendState* Device::CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup)
{
    return /*DX11BlendState::Create(m_device, debugName, setup);*/NULL;
}

RasteriserState* Device::CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup)
{
    return /*DX11RasteriserState::Create(m_device, debugName, setup);*/NULL;
}

DepthStencilState* Device::CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup)
{
    return /*DX11DepthStencilState::Create(m_device, debugName, setup);*/NULL;
}

ConstantBuffer* Device::CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic)
{
    return /*DX11ConstantBuffer::Create(m_device, debugName, data, num, isDynamic);*/NULL;
}

VertexShader* Device::CreateVertexShader(ShaderCode* shaderCode, bool assertOnError)
{
    /*return DX11VertexShader::Create(m_device, shaderCode, assertOnError);*/return NULL;
}

PixelShader* Device::CreatePixelShader(ShaderCode* shaderCode, bool assertOnError)
{
    /*return DX11PixelShader::Create(m_device, shaderCode, assertOnError);*/return NULL;
}

void Device::RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef, LightingConfig* overrideLightingConfig)
{
    /*#ifdef DEBUG_ALLOW_SHADER_REBUILD
    DX11VertexShader* deviceVertexShader = (DX11VertexShader*)*vertexShaderRef;
    DX11PixelShader* devicePixelShader = (DX11PixelShader*)*pixelShaderRef;

    VertexShader* vertexShader = NULL;
    PixelShader* pixelShader = NULL;

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(deviceVertexShader->m_shaderCodeSetup, overrideLightingConfig, false));
    if (vertexShaderCode.get())
    vertexShader = CreateVertexShader(vertexShaderCode.get(), false);

    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(devicePixelShader->m_shaderCodeSetup, overrideLightingConfig, false));
    if (pixelShaderCode.get())
    pixelShader = CreatePixelShader(pixelShaderCode.get(), false);

    if (vertexShaderCode && pixelShaderCode)
    {
    delete *vertexShaderRef;
    delete *pixelShaderRef;

    *vertexShaderRef = vertexShader;
    *pixelShaderRef = pixelShader;
    }
    else
    {
    delete vertexShader;
    delete pixelShader;
    }
    #endif*/
}

void* Device::Map(ConstantBuffer* constantBuffer)
{
    /*DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    return MapGenericBuffer(deviceBuffer);*/return NULL;
}

void Device::Unmap(ConstantBuffer* constantBuffer)
{
    /*DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    UnmapGenericBuffer(deviceBuffer);*/
}

// note: this doesn't do CopyTexture(), probably it should
Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
    /*HRESULT hres;

    DX11Texture* deviceSrcTexture = (DX11Texture*)srcTexture;
    ID3D11Resource* dxSrcResource = deviceSrcTexture->m_resource;

    ID3D11Texture2D* dxSrcTexture2D = NULL;
    hres = dxSrcResource->QueryInterface(__uuidof(ID3D11Texture2D), (LPVOID*)&dxSrcTexture2D);
    assert(SUCCEEDED(hres));

    D3D11_TEXTURE2D_DESC desc = { 0 };
    dxSrcTexture2D->GetDesc(&desc);

    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;

    ID3D11Texture2D* dxDstTexture2D = NULL;
    hres = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture2D);
    assert(SUCCEEDED(hres));

    std::string name = srcTexture->GetName();
    name.append("-staging");

    Texture* dstTexture = DX11Texture::Create(m_device, name, dxDstTexture2D, NULL, desc.Width, desc.Height, DX11Texture::Type_Readable);

    dxSrcTexture2D->Release();

    return dstTexture;*/return NULL;
}

void* Device::Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    /*assert(!read || texture->GetType() == DX11Texture::Type_Readable); // can only read from textures created from CreateStagingTextureToRead()

    DX11Texture* nativeTexture = (DX11Texture*)texture;
    ID3D11Resource* resource = nativeTexture->m_resource;

    return InternalMap(resource, lod, read, write, rowPitch, depthPitch);*/return NULL;
}

void Device::Unmap(Texture* texture, UINT lod)
{
    /*DX11Texture* nativeTexture = (DX11Texture*)texture;
    ID3D11Resource* resource = nativeTexture->m_resource;

    m_immediateContext->Unmap(resource, lod);*/
}

void Device::AddPostProcess(PostProcess* postProcess, const int postProcessFlags, const int forcedIndex)
{
    /*m_effectStack->AddPostProcess(this, postProcess, postProcessFlags, forcedIndex);*/
}

void Device::RemovePostProcess(PostProcess* postProcess)
{
    /*m_effectStack->RemovePostProcess(this, postProcess);*/
}

Texture* Device::GetDepthStencilTexture() const
{
    /*return m_frameViewVars->m_depthStencilTexture;*/return NULL;
}

Texture* Device::GetDeferredNormalsTexture() const
{
    /*return m_frameViewVars->m_deferredLighting->GetNormal();*/return NULL;
}

Texture* Device::GetTransparentPassTarget()
{
    /*return m_effectStack->GetHead(this);*/return NULL;
}

void Device::ClearRenderTarget(Texture* texture, float* clearColour4)
{
#if 0
    assert(texture->GetType() == Texture::RenderTarget);

    if (clearColour4 == NULL)
        clearColour4 = g_clearColour;

    DX11RenderTargetTexture* dxTexture = (DX11RenderTargetTexture*)texture;

#ifdef USE_SRGB
    float srgbClearColour4[4];
    bool srgbise = dxTexture->m_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

#ifdef DEFERRED_LIGHTING
    Texture* effectHeadTexture = m_effectStack->GetHead(this);
    DX11RenderTargetTexture* deviceHeadTexture = (DX11RenderTargetTexture*)effectHeadTexture;

    if (texture->GetName() == "DeferredDiffuse" /*&& deviceHeadTexture->m_format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB*/)
        srgbise = true; // we'll CopyTexture from it, so the clear colour needs fixing
#endif

    if (srgbise)
    {
        srgbClearColour4[0] = SRGBiseChannel(clearColour4[0]);
        srgbClearColour4[1] = SRGBiseChannel(clearColour4[1]);
        srgbClearColour4[2] = SRGBiseChannel(clearColour4[2]);
        srgbClearColour4[3] = clearColour4[3];
        clearColour4 = srgbClearColour4;
    }
#endif

    m_immediateContext->ClearRenderTargetView(dxTexture->m_renderTargetView, clearColour4);
#endif
}

void Device::ClearCurrentDepthStencil()
{
    //m_immediateContext->ClearDepthStencilView(m_currentRenderTargets.m_depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

void Device::SetVertexShader(VertexShader* shader)
{
    /*DX11VertexShader* deviceVertexShader = (DX11VertexShader*)shader;
    m_immediateContext->VSSetShader(deviceVertexShader->m_vertexShader, NULL, 0);*/
}

void Device::SetPixelShader(PixelShader* shader)
{
    /*DX11PixelShader* devicePixelShader = (DX11PixelShader*)shader;
    m_immediateContext->PSSetShader(devicePixelShader->m_pixelShader, NULL, 0);*/
}

void Device::SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
    /*DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->VSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);*/
}

void Device::SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
    /*DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->PSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);*/
}

void Device::SetTopology(Topology topology)
{
    /*D3D_PRIMITIVE_TOPOLOGY dxTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    switch (topology)
    {
    case Topology_Points:   dxTopology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;      break;
    case Topology_TriList:  dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;   break;
    case Topology_TriStrip: dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;  break;
    case Topology_LineList: dxTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;       break;
    default:                assert(0);                                          break;
    }
    m_immediateContext->IASetPrimitiveTopology(dxTopology);*/
}

// TODO: i've now moved this code to SetCamera
// probably should do the same in dx11 and remove thus function
void Device::SetPerViewConstants()
{
    Camera* camera = GetCamera();

    /*{
    ConstantBufferMapHelper<PerFrameVertexConstantBuffer> vertex(this, m_perFrameVertexConstantBuffer);
    }
    SetVertexConstantBuffer(VertexConstantBufferID_PerFrame, m_perFrameVertexConstantBuffer);

    {
    ConstantBufferMapHelper<PerFramePixelConstantBuffer> pixel(this, m_perFramePixelConstantBuffer);
    PerFramePixelConstantBuffer* cb = pixel.GetData();

    cb->m_invView = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix()));
    }
    SetPixelConstantBuffer(PixelConstantBufferID_PerFrame, m_perFramePixelConstantBuffer);

    #ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->SetPerFrameDeferredConstants(camera, (const DirectX::XMFLOAT4*)g_clearColour);
    #endif*/
}

void Device::SetDefaultScissor()
{
    /*m_immediateContext->RSSetScissorRects(1, &m_viewportRect);*/
}

void Device::SetDeferredLights(const Light* lights, const size_t numLights)
{
#ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->SetDeferredLights(lights, numLights);
#endif
}

void Device::RestoreGlobalLightingConstantBuffer()
{
    /*SetPixelConstantBuffer(PixelConstantBufferID_Lighting, m_lightingPixelConstantBuffer);*/
}

// TODO: this is excessive, we can split object from view/proj at the cost of an extra multiply in the vertex shader
void Device::BuildPerObjectVertexConstantBuffer(PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    /*cb->m_world =
    XMMatrixTranspose(worldMatrix);

    cb->m_worldView =
    XMMatrixTranspose(
    worldMatrix *
    camera->GetViewMatrix());

    cb->m_worldViewProjection =
    XMMatrixTranspose(
    worldMatrix *
    camera->GetViewMatrix() *
    camera->GetProjMatrix());*/
}

void Device::ClearShaderResources()
{
    /*ID3D11ShaderResourceView* rtv[MaxRenderTargets];
    memset(&rtv, 0, sizeof(rtv));

    m_immediateContext->PSSetShaderResources(0, MaxRenderTargets, &rtv[0]);*/
}

void Device::SetVertexShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler)
{
    /*DX11Texture* nativeTexture = (DX11Texture*)texture;
    DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;

    m_immediateContext->VSSetShaderResources((UINT)slot, 1, &nativeTexture->m_shaderResourceView);
    m_immediateContext->VSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);*/
}

void Device::SetPixelShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler)
{
    /*if (texture == NULL)
    {
    texture = m_nullTexture;
    sampler = m_nullSampler;
    }

    DX11Texture* nativeTexture = (DX11Texture*)texture;
    DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;

    m_immediateContext->PSSetShaderResources((UINT)slot, 1, &nativeTexture->m_shaderResourceView);
    m_immediateContext->PSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);*/
}

void Device::PushBlendState(BlendState* state)
{
    /*DX11BlendState* deviceState = (DX11BlendState*)state;

    m_blendStateStack.push_back(state);
    m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);*/
}

void Device::PopBlendState()
{
    /*m_blendStateStack.pop_back();

    assert(m_blendStateStack.size());
    BlendState* state = m_blendStateStack.back();
    DX11BlendState* deviceState = (DX11BlendState*)state;

    m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);*/
}

void Device::PushRasteriserState(RasteriserState* state)
{
    /*DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

    m_rasteriserStateStack.push_back(state);
    m_immediateContext->RSSetState(deviceState->m_state);*/
}

void Device::PopRasteriserState()
{
    /*m_rasteriserStateStack.pop_back();

    assert(m_rasteriserStateStack.size());
    RasteriserState* state = m_rasteriserStateStack.back();
    DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

    m_immediateContext->RSSetState(deviceState->m_state);*/
}

void Device::PushDepthStencilState(DepthStencilState* state, unsigned int stencilRef)
{
    /*DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state;

    DepthStencilStateAndStencilRef data;
    data.m_state = state;
    data.m_stencilRef = stencilRef;
    m_depthStencilStateStack.push_back(data);

    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, stencilRef);*/
}

void Device::PopDepthStencilState()
{
    /*m_depthStencilStateStack.pop_back();

    assert(m_depthStencilStateStack.size());

    DepthStencilStateAndStencilRef& state = m_depthStencilStateStack.back();
    DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state.m_state;
    UINT stencilRef = state.m_stencilRef;

    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, state.m_stencilRef);*/
}

void Device::PushDebugEvent(const char* text)
{
    /*if (m_annotation)
    {
    const size_t bufferCount = 256;
    wchar_t buffer[bufferCount];
    size_t numConverted;
    mbstowcs_s(&numConverted, buffer, text, bufferCount);

    m_annotation->BeginEvent(buffer);
    }*/

#ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.push_back(text);
#endif
}

void Device::PopDebugEvent()
{
    /*if (m_annotation)
    m_annotation->EndEvent();*/

#ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.pop_back();
#endif
}

void Device::BeginScenePass(const SceneRenderPass sceneRenderPass)
{
    m_debugWireframe = (GetAsyncKeyState('Z') != 0); // TODO: move to start of frame, or something

    if (m_debugWireframe)
        PushRasteriserState(m_wireframeRasteriserState);
}

void Device::EndScenePass()
{
    if (m_debugWireframe)
        PopRasteriserState();
}

bool Device::IsScenePassWireframe()
{
    return m_debugWireframe;
}

void Device::DrawUnitSphere(const DirectX::XMMATRIX matrix)
{
    /*m_noGBufferUnitSphere->Render(this, matrix);*/
}

void Device::CopyTexture(Texture* src, Texture* dst)
{
    /*DX11Texture* dxDst = (DX11Texture*)dst;
    DX11Texture* dxSrc = (DX11Texture*)src;

    assert(dst->GetType() == Texture::RenderTarget || dst->GetType() == DX11Texture::Type_Readable);

    m_immediateContext->CopyResource(dxDst->m_resource, dxSrc->m_resource);*/
}

void Device::ApplyDeferredLighting()
{
#ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->ApplyLighting(
        m_frameViewVars->m_renderTargetTexture,
        m_frameViewVars->m_depthStencilTexture);
#endif
}

void Device::SetSunPosition(const DirectX::XMFLOAT3& sunPosition, float radius)
{
#ifdef GOD_RAYS
    m_godRays->SetSunPosition(sunPosition, radius);
#endif
}

void Device::RebuildAllShaders()
{
    Log("Rebuilding shaders...\n");

    Mesh::RebuildAllShaders(this);

#ifdef DEFERRED_LIGHTING
    m_mainDeferredLighting->RebuildShaders(this);
#endif

    FullScreenEffect::RebuildAllShaders(this);
}

ScopedDebugEvent::ScopedDebugEvent(class Device* device, const char* text)
{
#ifdef DEBUG_USE_EVENT_MARKERS
    m_device = device;
    m_device->PushDebugEvent(text);
#endif
}

ScopedDebugEvent::~ScopedDebugEvent()
{
#ifdef DEBUG_USE_EVENT_MARKERS
    m_device->PopDebugEvent();
#endif
}
