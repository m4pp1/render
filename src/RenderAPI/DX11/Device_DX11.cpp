// TOOO: should break context stuff out into own class, per d3d abstraction?

#include "stdafx.h"
#include "RenderAPI/Device.h"
#include "RenderAPI/Core/Camera/Camera.h"
#include "RenderAPI/DX11/Buffer/DX11VertexBuffer.h"
#include "RenderAPI/DX11/Buffer/DX11IndexBuffer.h"
#include "RenderAPI/DX11/Buffer/DX11ConstantBuffer.h"
#include "RenderAPI/DX11/Texture/DX11Texture.h"
#include "RenderAPI/DX11/Texture/DX11RenderTargetTexture.h"
#include "RenderAPI/DX11/Texture/DX11DepthStencilTexture.h"
#include "RenderAPI/DX11/Texture/DX11TextureSampler.h"
#include "RenderAPI/DX11/DX11ShaderCode.h"
#include "RenderAPI/DX11/DX11VertexShader.h"
#include "RenderAPI/DX11/DX11PixelShader.h"
#include "RenderAPI/DX11/State/DX11BlendState.h"
#include "RenderAPI/DX11/State/DX11RasteriserState.h"
#include "RenderAPI/DX11/State/DX11DepthStencilState.h"
#include "RenderAPI/DX11/Pass/DX11RenderPass.h"
#include "RenderAPI/DX11/DX11PipelineState.h"
#include "RenderAPI/DX11/DX11Material.h"
#include "RenderAPI/Core/Manager/MaterialManager.h"
#include "RenderAPI/Core/DebugUtil/Locators.h"
#include "RenderAPI/Core/DebugUtil/Text.h"
#include "RenderAPI/Core/DebugUtil/Line.h"
#include "RenderAPI/Core/DebugUtil/Sphere.h"
#include "RenderAPI/Core/DebugUtil/Options/DebugOptions.h"
#include "RenderAPI/Core/Manager/TextureManager.h"
#include "RenderAPI/Core/Light/Light.h"
#include "RenderAPI/Core/ImageLoader/ImageLoader.h"
#include "RenderAPI/Core/PostProcess/PassChain.h"
#include "RenderAPI/Base/Material/Material.h"
#include "RenderAPI/Base/Texture/TextureSetup.h"
#include "RenderAPI/Base/Texture/Texture.h"
#include "RenderAPI/Base/State/BlendState.h"
#include "RenderAPI/Base/State/PipelineState.h"
#include "RenderAPI/DeviceOptions.h"
#include "Renderer/Resources/Resources.h" // DEP_TODO: 
#include "Renderer/Mesh/Mesh.h" // DEP_TODO: 
#include "Renderer/Mesh/UnitSphere.h" // DEP_TODO: 
#include "Renderer/Feature/FullScreenEffect.h"
#include "Renderer/Feature/DeferredLighting.h"
#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
#include "Renderer/Feature/PostProcess/PostProcessStack.h"
#include "Renderer/Feature/PostProcess/AntiAlias.h"
#include "Renderer/Feature/PostProcess/Bloom.h"
#include "Renderer/Feature/PostProcess/ChromaticShift.h"
#include "Renderer/Feature/PostProcess/ToonShading.h"
#include "Renderer/Feature/PostProcess/ToonOutline.h"
#include "Renderer/Feature/PostProcess/ToneMap.h"
#include "Renderer/Feature/PostProcess/SSAO.h"
#include "Renderer/Feature/PostProcess/GodRays.h"
#endif
#include "System/FileSystem.h"
#include <d3d11_1.h>

// where possible, device DEFINES should go in DeviceOptions.h, or DebugUtil/Options/* for debugs

#pragma comment(lib, "D3D11.lib")

const bool DeviceDebug_ReportLeaks = 1;

DXGI_FORMAT SRGBiseFormat(DXGI_FORMAT format)
{
#ifdef USE_SRGB
    switch (format)
    {
    case DXGI_FORMAT_R8G8B8A8_UNORM:
        return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
        break; // already converted to SRGB by something else, ok

    case DXGI_FORMAT_BC1_UNORM:
        return DXGI_FORMAT_BC1_UNORM_SRGB;

    case DXGI_FORMAT_BC3_UNORM:
        return DXGI_FORMAT_BC3_UNORM_SRGB;

    case DXGI_FORMAT_R32G32B32A32_FLOAT:
    case DXGI_FORMAT_R16G16B16A16_FLOAT:
    case DXGI_FORMAT_R32_FLOAT:
    case DXGI_FORMAT_R16_FLOAT:
        break; // floats, don't need to be SRGB as they have plenty of range, ok

    default:
        assert(false); // unhandled
    }
#endif

    return format;
}

bool IsCompressedFormat(DXGI_FORMAT format)
{
    switch (format)
    {
    case DXGI_FORMAT_BC1_UNORM:
    case DXGI_FORMAT_BC3_UNORM:
    case DXGI_FORMAT_BC1_UNORM_SRGB:
    case DXGI_FORMAT_BC3_UNORM_SRGB:
        return true;
    }

    return false;
}

float SRGBiseChannel(float val)
{
#ifdef USE_SRGB
    #if 1
    const float gamma = 2.2f;
    return powf(val, gamma);
    #else
    // SRGB is not exactly gamma 2.2
    // from https://gamedevdaily.io/the-srgb-learning-curve-773b7f68cf7a#.wi26yjg8t
    // apparently this is what D3DX_FLOAT_to_SRGB does
    // haha, this looks worse - the clear colour comes out too bright
    if (val < 0.0031308f)
        val *= 12.92f;
    else
        val = 1.055f * pow(val, 1.0f / 2.4f) - 0.055f;
    return val;
    #endif
#else
    return val;
#endif
}

// tbh, i'm not certain about this one
// you'd think since the clear colour needs to go through it, that lighting would too
DirectX::XMFLOAT3 SRGBiseColour(const DirectX::XMFLOAT3& colour)
{
#if defined(USE_SRGB) && 0 // leaving this off as imo looks better without it and is simpler
    DirectX::XMFLOAT3 newCol;
    newCol.x = SRGBiseChannel(colour.x);
    newCol.y = SRGBiseChannel(colour.y);
    newCol.z = SRGBiseChannel(colour.z);
    return newCol;
#else
    return colour;
#endif
}

Device::Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig)
    :   m_width(width)
    ,   m_height(height)
    ,   m_lightingConfig(lightingConfig)
    ,   m_activeCamera(NULL)
    ,   m_mainDepthStencilTexture(NULL)
    ,   m_annotation(NULL)
    ,   m_mainDeferredLighting(NULL)
    ,   m_frameViewVars(NULL)
    ,   m_debugWireframe(false)
{
    assert(!sm_device);
    sm_device = this;

    InitCommon();

    assert(m_lightingConfig.m_numLights < MaxLights);

    m_currentRenderTargets.m_numTargets = 0;

    CreateSwapChain(hWnd);
    CreateEventMarkerInterface();
    CreateDefaultDepthBuffer();
    CreateBackBuffer();
    SetupViewport();
    SetDefaultScissor();
    CreateConstantBuffers();
    CreateNullCamera();
    CreateDefaultRasterizerState();
    CreateDefaultBlendState();
    CreateNullTextureAndSampler();
    CreateFullScreenShaders();

#if 0 // TODO: fixme: UnitSphere now needs a Pipeline
    const int SphereSubdiv = 8;
    m_noGBufferUnitSphere = new UnitSphere(this, SphereSubdiv, SphereSubdiv, false, false);
#endif

#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
    m_effectStack = new PostProcessStack(m_backBuffer);

    #ifdef DEFERRED_LIGHTING
    m_mainDeferredLighting = new DeferredLighting(this, lightingConfig, GetWidth(), GetHeight());
    #endif

    m_toneMap = new ToneMap(this); // nb. will be deleted by EffectStack
    m_effectStack->AddPostProcess(this, m_toneMap);

    #ifdef TOON
    assert(m_mainDeferredLighting);
    ToonShading* toonShading = new ToonShading(this, m_mainDeferredLighting->GetDiffuse());
    m_effectStack->AddPostProcess(this, toonShading, PostProcessStack::Flag_StartDisabled);
    #endif

    #ifdef USE_SSAO
    assert(m_mainDeferredLighting);
    m_effectStack->AddPostProcess(this, new SSAO(this, m_mainDepthStencilTexture, m_mainDeferredLighting->GetNormal()), 0);
    #endif

    #ifdef ANTI_ALIAS
    assert(m_mainDeferredLighting);
    m_effectStack->AddPostProcess(this, new AntiAlias(this, m_mainDeferredLighting->GetNormal()));
    #endif

    #ifdef BLOOM
    m_effectStack->AddPostProcess(this, new Bloom(this));
    #endif

    #ifdef GOD_RAYS
    assert(m_mainDeferredLighting);
    m_godRays = new GodRays(this, m_mainDepthStencilTexture); // nb. will be deleted by EffectStack
    m_effectStack->AddPostProcess(this, m_godRays, PostProcessStack::Flag_StartDisabled);
    #endif

    #ifdef TOON
    assert(m_mainDeferredLighting);
    m_effectStack->AddPostProcess(this, new ToonOutline(this, toonShading, m_mainDeferredLighting->GetNormal(), m_mainDepthStencilTexture), PostProcessStack::Flag_NoTweakGroup);
    #endif

    #ifdef CHROMATIC_SHIFT
    m_effectStack->AddPostProcess(this, new ChromaticShift(this), PostProcessStack::Flag_StartDisabled);
    #endif
#endif

    Locators::Init(this);
    Text::Init(this);
    Line::Init(this);
    Sphere::Init(this);

    m_defaultViewVars.m_isClippingPass = false;
    m_defaultViewVars.m_deferredLighting = m_mainDeferredLighting;
    m_defaultViewVars.m_renderTargetTexture = NULL;
    m_defaultViewVars.m_depthStencilTexture = m_mainDepthStencilTexture;
    m_frameViewVars = &m_defaultViewVars; // startup fudge
}

Device::~Device()
{
    Sphere::Done();
    Line::Done();
    Text::Done();
    Locators::Done();

#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
    delete m_effectStack;
#endif

    #ifdef DEFERRED_LIGHTING
    delete m_mainDeferredLighting;
    #endif

    delete m_noGBufferUnitSphere;

    // CreateFullScreenShaders()
    DestroyFullScreenShaders();

    // CreateDefaultBlendState
    assert(m_blendStateStack.size() == 1);
    delete m_defaultBlendState;

    // CreateNullTextureAndSampler
    TextureManager::Free(m_nullTexture);
    delete m_nullSampler;

    // CreateDefaultRasterizerState
    assert(m_rasteriserStateStack.size() == 1);
    delete m_wireframeRasteriserState;
    delete m_defaultRasteriserState;

    // CreateNullCamera
    delete m_nullCamera;

    // CreateConstantBuffers
    delete m_perFrameVertexConstantBuffer;
    delete m_perObjectVertexConstantBuffer;
    delete m_perFramePixelConstantBuffer;
    delete m_perObjectPixelConstantBuffer;
    delete m_lightingPixelConstantBuffer;

    // CreateBackBuffer
    TextureManager::Free(m_backBuffer);

    // CreateDepthBuffer
    m_immediateContext->OMSetDepthStencilState(NULL, 0); // failed attempt to fix intref
    assert(m_depthStencilStateStack.size() == 1);
    delete m_depthStencilState;
    delete m_debugDepthStencilState;
    TextureManager::Free(m_mainDepthStencilTexture);

    // CreateEventMarkerInterface
    if (m_annotation)
        m_annotation->Release();

    // CreateSwapChain()
    m_swapChain->Release();

    m_immediateContext->OMSetBlendState(NULL, NULL, 0xffffffff); // failed attempt to fix intref
    m_immediateContext->ClearState();
    m_immediateContext->Flush();
    m_immediateContext->Release();

    #ifdef DEBUG_CREATE_DEBUG_DEVICE
    if (DeviceDebug_ReportLeaks && m_device)
    {
        const UINT D3D11_RLDO_IGNORE_INTERNAL = 4; // cheeky reserved usage. ignores intrefs which i can't figure out how to clear
        ID3D11Debug* debugDev;
        m_device->QueryInterface(__uuidof(ID3D11Debug), reinterpret_cast<void**>(&debugDev));
        debugDev->ReportLiveDeviceObjects(D3D11_RLDO_FLAGS (D3D11_RLDO_SUMMARY | D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL));
        debugDev->Release();
    }
    #endif

    m_device->Release();

    DoneCommon();

    assert(sm_device);
    sm_device = NULL;
}

// Tonemap's DYNAMIC_EXPOSURE doesn't work well in the viewer scene
void Device::HACK_SetToneMapLumContrib(float value)
{
#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
    m_toneMap->SetLumContrib(value);
#endif
}

void Device::HACK_EnableGodRays(bool value)
{
#ifdef GOD_RAYS
    m_effectStack->SetPostProcessEnabled(m_godRays, value);
#endif
}

void Device::CreateSwapChain(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 1;
    sd.BufferDesc.Width = m_width;
    sd.BufferDesc.Height = m_height;
#if 0 // debug
    sd.BufferDesc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
#elif defined(SRGB_PRESENT)
    sd.BufferDesc.Format = SRGBiseFormat(DXGI_FORMAT_R8G8B8A8_UNORM);
#else
    sd.BufferDesc.Format = /*SRGBiseFormat*/(DXGI_FORMAT_R8G8B8A8_UNORM); // << i think this SRGBiseFormat might actually be wrong. vulkan doesn't detect an srgb back buffer
#endif

    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    // scd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;     // allow full-screen switching http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-4

    D3D_FEATURE_LEVEL featureLevels = D3D_FEATURE_LEVEL_11_0;

    HRESULT hr = S_OK;
    D3D_FEATURE_LEVEL featureLevel;

    UINT flags = 0;
#ifdef DEBUG_CREATE_DEBUG_DEVICE
    flags = D3D11_CREATE_DEVICE_DEBUG/* | D3D11_CREATE_DEVICE_DEBUGGABLE*/;
#endif

    if (FAILED(hr = D3D11CreateDeviceAndSwapChain(
        NULL, // default adapter
        D3D_DRIVER_TYPE_HARDWARE,
        NULL,
        flags,
        &featureLevels,
        1,
        D3D11_SDK_VERSION,
        &sd,
        &m_swapChain,
        &m_device,
        &featureLevel,
        &m_immediateContext)))
    {
        assert(false);
    }

#if defined(DEBUG_CREATE_DEBUG_DEVICE) && defined(DEBUG_BREAK_ON_ERROR)
    ID3D11Debug* debugDev;
    if (SUCCEEDED(m_device->QueryInterface(__uuidof(ID3D11Debug), reinterpret_cast<void**>(&debugDev))))
    {
        ID3D11InfoQueue *d3dInfoQueue = nullptr;
        if (SUCCEEDED(debugDev->QueryInterface(__uuidof(ID3D11InfoQueue), (void**)&d3dInfoQueue)))
        {
            d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_CORRUPTION, true);
            d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_ERROR, true);
            #ifdef DEBUG_BREAK_ON_WARNING
            d3dInfoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_WARNING, true);
            #endif

            d3dInfoQueue->Release();
        }

        debugDev->Release();
    }
#endif
}

void Device::CreateEventMarkerInterface()
{
    HRESULT hr = m_immediateContext->QueryInterface(__uuidof(ID3DUserDefinedAnnotation), reinterpret_cast<void**>(&m_annotation));
    if (!SUCCEEDED(hr))
        Log("failed to create ID3DUserDefinedAnnotation"); // apparently fails pre-win7
}

// https://msdn.microsoft.com/en-gb/library/windows/desktop/bb205074(v=vs.85).aspx
// refer to this when we want to read from depth buffer (affects Format and BindFlags)
void Device::CreateDefaultDepthBuffer()
{
    m_mainDepthStencilTexture = (DX11DepthStencilTexture*)CreateDepthBuffer(ResourceName("DefaultDepthBuffer"), m_width, m_height);

    // create the state
    DepthStencilStateSetup dsSetup;
    m_depthStencilState = CreateDepthStencilState(ResourceName("DefaultDSS"), dsSetup);

    // Bind depth stencil state
    PushDepthStencilState(m_depthStencilState, 1);

    // create the debug depth stencil state
    dsSetup.m_depthTest = false;
    m_debugDepthStencilState = CreateDepthStencilState(ResourceName("DebugDSS"), dsSetup);
}

void Device::CreateBackBuffer()
{
    // http://www.directxtutorial.com/Lesson.aspx?lessonid=11-4-3
    // set output

    // get the address of the back buffer
    ID3D11Texture2D *backBuffer;
    m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBuffer);

    D3D11_TEXTURE2D_DESC desc;
    backBuffer->GetDesc(&desc);

    // use the back buffer address to create the render target
    m_backBuffer = (DX11RenderTargetTexture*)InternalCreateRenderTarget(ResourceName("BackBuffer"), desc.Width, desc.Height, desc.Format, backBuffer, true);
}

void Device::SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil, const bool readOnlyDepthStencil)
{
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
}

void Device::InternalSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *ppRenderTargetViews, ID3D11DepthStencilView *pDepthStencilView)
{
    m_currentRenderTargets.m_numTargets = numViews;
    memcpy(m_currentRenderTargets.m_rtView, ppRenderTargetViews, sizeof(ID3D11RenderTargetView*) * numViews);
    m_currentRenderTargets.m_depthStencilView = pDepthStencilView;

    m_immediateContext->OMSetRenderTargets(numViews, ppRenderTargetViews, pDepthStencilView); // only this should directly call OMSetRenderTargets() or Clear() won't work

    // Set the viewport (guess, also very clunky)
    ID3D11Resource* resource = NULL;
    ppRenderTargetViews[0]->GetResource(&resource);

    ID3D11Texture2D* tex2D = NULL;
    resource->QueryInterface(__uuidof(ID3D11Texture2D), (LPVOID*)&tex2D);

    D3D11_TEXTURE2D_DESC texDesc;
    tex2D->GetDesc(&texDesc);

    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));

    viewport.TopLeftX = 0;
    viewport.TopLeftY = 0;
    viewport.Width = (FLOAT)texDesc.Width;
    viewport.Height = (FLOAT)texDesc.Height;
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;

    InternalSetViewport(viewport);

    tex2D->Release();
    resource->Release();
}

void Device::SetupViewport()
{
    // Set the viewport
    D3D11_VIEWPORT viewport;
    ZeroMemory(&viewport, sizeof(D3D11_VIEWPORT));

    viewport.TopLeftX = 0;
    viewport.TopLeftY = 0;
    viewport.Width = (FLOAT)m_width;
    viewport.Height = (FLOAT)m_height;
    viewport.MinDepth = 0.0f;
    viewport.MaxDepth = 1.0f;

    InternalSetViewport(viewport);
}

void Device::InternalSetViewport(const D3D11_VIEWPORT& viewport)
{
    m_immediateContext->RSSetViewports(1, &viewport);

    // update some cache variables
    m_viewportRect.left = (LONG)(viewport.TopLeftX);
    m_viewportRect.top = (LONG)(viewport.TopLeftY);
    m_viewportRect.right = (LONG)(viewport.TopLeftX + viewport.Width);
    m_viewportRect.bottom = (LONG)(viewport.TopLeftY + viewport.Height);

    // update scissor rect from m_viewportRect
    SetDefaultScissor();
}

void Device::CreateConstantBuffers()
{
    m_perFrameVertexConstantBuffer = CreateConstantBuffer(std::string("devicePerFrameVCB"), NULL, sizeof(PerFrameVertexConstantBuffer), true);
    m_perObjectVertexConstantBuffer = CreateConstantBuffer(std::string("devicePerObjectVCB"), NULL, sizeof(PerObjectVertexConstantBuffer), true);

    m_perFramePixelConstantBuffer = CreateConstantBuffer(std::string("devicePerFramePCB"), NULL, sizeof(PerFramePixelConstantBuffer), true);
    m_perObjectPixelConstantBuffer = CreateConstantBuffer(std::string("devicePerObjectPCB"), NULL, sizeof(PerObjectPixelConstantBuffer), true);

    m_lightingPixelConstantBuffer = CreateConstantBuffer(std::string("deviceLightingPCB"), NULL, sizeof(LightingPixelConstantBuffer), true);
    
    /* set some default lights
    DirectX::XMFLOAT3 ambientLight = DirectX::XMFLOAT3(0.2f, 0.2f, 0.2f);

    Light dirLight;
    dirLight.mVector = DirectX::XMFLOAT3(0, 0, -1);
    dirLight.mIsDirectional = true;
    dirLight.mColour = DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f);
    const Light* sceneLights[] = { &dirLight };

    SetGlobalLights(ambientLight, sceneLights, sizeof(sceneLights) / sizeof(sceneLights[0]));*/
}

void Device::CreateNullCamera()
{
    Camera::PerspectiveVars nullPerspectiveVars;
    nullPerspectiveVars.m_aspect = GetAspect();
    m_nullCamera = new Camera;
    m_nullCamera->SetPerspectiveVars(nullPerspectiveVars);
}

void Device::CreateDefaultRasterizerState()
{
    RasteriserStateSetup setup;
    setup.m_cullMode = CullMode_Back;

    m_defaultRasteriserState = CreateRasteriserState(ResourceName("defaultRS"), setup);

    setup.m_wireframe = true;
    m_wireframeRasteriserState = CreateRasteriserState(ResourceName("wireframeRS"), setup);

    PushRasteriserState(m_defaultRasteriserState);
}

void Device::CreateDefaultBlendState()
{
    BlendStateSetup defaultBlendState;
    m_defaultBlendState = CreateBlendState(ResourceName("defaultBS"), defaultBlendState);
    PushBlendState(m_defaultBlendState);
}

void Device::CreateNullTextureAndSampler()
{
    m_nullTexture = CreateRenderTarget(ResourceName("NullTexture"), 1, 1, DeviceRenderTargetFormat_ARGB_U8);
    
    TextureSamplerSetup tsSetup;
    m_nullSampler = CreateTextureSampler(tsSetup, 1); // TODO: CreateTextureSampler should probably take a ResourceName (also we should probably expose a default interpolating sampler)
}

void Device::CreateFullScreenShaders()
{
    memset(m_fullScreenShader, 0, sizeof(m_fullScreenShader));

    std::vector<std::string> defines;
    m_fullScreenShader[FullScreenShader_Copy] = new FullScreenEffect(this, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);

    defines.push_back("COPY_RRR");
    m_fullScreenShader[FullScreenShader_CopyRRR] = new FullScreenEffect(this, "CopyVertex.hlsl", "CopyPixel.hlsl", defines);

    defines.clear();
    m_fullScreenShader[FullScreenShader_LineariseDepth] = new FullScreenEffect(this, "CopyVertex.hlsl", "LineariseDepthPixel.hlsl", defines);
}

void Device::DestroyFullScreenShaders()
{
    for (unsigned int i = 0; i < num_FullScreenShader; ++i)
    {
        delete m_fullScreenShader[i];
    }
}

void Device::RenderFullScreenShader(FullScreenShader fullScreenShader)
{
    m_fullScreenShader[fullScreenShader]->Render(this);
}

Texture* Device::CreateTexture(const TextureSetup& setup)
{
    std::vector<unsigned char*> pixels;
    ImageLoader::LoadResult result;

    // load all images
    bool first = true;
    for (std::vector<std::string>::const_iterator iter = setup.m_filenames.begin(); iter != setup.m_filenames.end(); ++iter, first = false)
    {
        const char* filename = iter->c_str();

        ImageLoader::LoadResult fileResult;
        bool ok = ImageLoader::Load(filename, 4, fileResult);
        assert(ok);

        if (first)
            result = fileResult;
        else
            assert(result == fileResult);

        pixels.push_back(fileResult.bytes);
    }

    // set format
    DXGI_FORMAT format;
    switch (result.format)
    {
    case ImageLoader::R8G8B8A8_UNORM:       format = DXGI_FORMAT_R8G8B8A8_UNORM;    break;
    case ImageLoader::R8G8B8A8_SNORM:       format = DXGI_FORMAT_R8G8B8A8_SNORM;    break;
    case ImageLoader::BC1_RGBA_UNORM_BLOCK: format = DXGI_FORMAT_BC1_UNORM;         break;
    case ImageLoader::BC3_UNORM_BLOCK:      format = DXGI_FORMAT_BC3_UNORM;         break;
    default: assert(false);
    }

    // if multiple files, move all into a single linear block: file major, mip minor
    if (setup.m_filenames.size() > 1)
    {
        result.bytes = new unsigned char[result.allMipsSize * pixels.size()];

        unsigned char* writePtr = result.bytes;
        for (std::vector<unsigned char*>::const_iterator iter = pixels.begin(); iter != pixels.end(); ++iter)
        {
            unsigned char* pixels = *iter;

            memcpy(writePtr, pixels, result.allMipsSize);
            writePtr += result.allMipsSize;

            ImageLoader::Free(pixels);
        }

        //BAD! result.allMipsSize *= pixels.size();
    }

    // SRGB handling
#ifdef USE_SRGB
    if (setup.m_forceLinear == false)
        format = SRGBiseFormat(format);
#endif

    bool generateMips = (result.numMips == 1);

    // build desc
    D3D11_TEXTURE2D_DESC desc;
    desc.Width = (UINT)result.width;
    desc.Height = (UINT)result.height;
    desc.MipLevels = generateMips ? 0 : (UINT)result.numMips;
    desc.ArraySize = (UINT)setup.m_filenames.size();
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = setup.m_isCubeMap ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;

    // dx seems to want to read more than one element from subArray[], even if we're generating mips
    // so pad result.mipData with some tolerable data
    unsigned int writeMips = result.numMips;
    if (generateMips)
    {
        uint32_t mipWidth = result.width;
        uint32_t mipHeight = result.height;

        uint32_t numMips = static_cast<uint32_t>(std::floor(std::log2(std::max(result.width, result.height)))) + 1;
        for(unsigned int mip = 0; mip < numMips; ++mip)
        {
            result.mipData[mip].rowPitch = mipWidth * result.bytesPerPixel;
            result.mipData[mip].offset = 0;

            if (mipWidth > 1) mipWidth /= 2;
            if (mipHeight > 1) mipHeight /= 2;
        }

        writeMips = numMips;
    }

    // use provided bitmaps
    std::vector<D3D11_SUBRESOURCE_DATA> subArray;
    for (unsigned int a = 0; a < desc.ArraySize; ++a)
    {
        for (unsigned int mip = 0; mip < writeMips; ++mip)
        {
            const ImageLoader::LoadResult::MipData& mipData = result.mipData[mip];
            D3D11_SUBRESOURCE_DATA sub;

            sub.pSysMem = result.bytes + mipData.offset + (a * result.allMipsSize);
            sub.SysMemPitch = (UINT)mipData.rowPitch;
            sub.SysMemSlicePitch = 0; // only for 3d images

            subArray.push_back(sub); // pretty sure we should increase MipLevels too
        }
    }

    // generate mipmaps if required (and possible)
    if (generateMips)
    {
        desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
        desc.MiscFlags |= D3D11_RESOURCE_MISC_GENERATE_MIPS;
    }

    // create texture
    ID3D11Texture2D* dxTexture;
    HRESULT hr = m_device->CreateTexture2D(&desc, &subArray[0], &dxTexture);
    assert(SUCCEEDED(hr));

    SetDebugObjectName(dxTexture, setup.m_name);

    // create shader resource view
    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
    viewDesc.Format = desc.Format;

    UINT mipLevels = generateMips ? -1 : (UINT)desc.MipLevels;
    if (setup.m_isCubeMap)
    {
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
        viewDesc.TextureCube.MipLevels = mipLevels;
        viewDesc.TextureCube.MostDetailedMip = 0;
    }
    else if (desc.ArraySize > 1)
    {
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        viewDesc.Texture2DArray.MostDetailedMip = 0;
        viewDesc.Texture2DArray.MipLevels = mipLevels;
        viewDesc.Texture2DArray.FirstArraySlice = 0;
        viewDesc.Texture2DArray.ArraySize = desc.ArraySize;
    }
    else
    {
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        viewDesc.Texture2D.MostDetailedMip = 0;
        viewDesc.Texture2D.MipLevels = mipLevels;
    }

    ID3D11ShaderResourceView* dxView;
    hr = m_device->CreateShaderResourceView(dxTexture, &viewDesc, &dxView);
    assert(SUCCEEDED(hr));
    SetDebugObjectName(dxView, setup.m_name);

    // generate mipmaps
    if (generateMips)
        m_immediateContext->GenerateMips(dxView);

    // TODO: move to ImageLoader
    UINT textureFlags = 0;
    if (result.IsSNORM())
        textureFlags |= Texture::Flag_SNORM; 

    DX11Texture* deviceTexture = DX11Texture::Create(m_device, setup.m_name, dxTexture, dxView, desc.Width, desc.Height, desc.MipLevels, Texture::CubeMap, textureFlags);
    return deviceTexture;
#if 0


    if (setup.m_filenames.size() > 1)
    {
        size_t numFaces = setup.m_filenames.size();
        LoadTextureResult* result = new LoadTextureResult[numFaces];

        D3D11_TEXTURE2D_DESC firstFaceDesc;
        UINT textureFlags = 0;

        for (unsigned int i = 0; i < numFaces; ++i)
        {
            const std::string& sideName = setup.m_filenames[i];

            std::wstring wName;
            wName.assign(sideName.begin(), sideName.end());

            result[i] = LoadTexture(wName.c_str(), setup.m_forceLinear, setup.m_forceWICLoader, setup.m_stripPath);
            assert(result[i].view);

            UINT sideTextureFlags = result[i].textureFlags;

            if (i == 0)
            {
                PopulateDesc(result[i].resource, firstFaceDesc);
                textureFlags = sideTextureFlags;
            }
            else
            {
                D3D11_TEXTURE2D_DESC desc;
                PopulateDesc(result[i].resource, desc);
                assert(desc.Width == firstFaceDesc.Width);
                assert(desc.Height == firstFaceDesc.Height);
                assert(sideTextureFlags == textureFlags);
            }
        }

        D3D11_TEXTURE2D_DESC desc;
        desc.Width = firstFaceDesc.Width;
        desc.Height = firstFaceDesc.Height;
        desc.MipLevels = firstFaceDesc.MipLevels;
        desc.ArraySize = (UINT)numFaces;
        desc.Format = firstFaceDesc.Format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = setup.m_isCubeMap ? D3D11_RESOURCE_MISC_TEXTURECUBE : 0;

        ID3D11Texture2D* dxDstTexture;
        HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(dxDstTexture, setup.m_name);

        for (UINT face = 0; face < numFaces; ++face)
        {
            for (UINT mip = 0; mip < desc.MipLevels; ++mip)
            {
                UINT dstIndex = face * desc.MipLevels + mip;

                m_immediateContext->CopySubresourceRegion(
                    dxDstTexture,
                    dstIndex,
                    0, 0, 0,
                    result[face].resource,
                    mip,
                    NULL);
            }

            result[face].resource->Release();
            result[face].view->Release();
        }

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
        viewDesc.Format = desc.Format;
        if (setup.m_isCubeMap)
        {
            viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
            viewDesc.TextureCube.MipLevels = desc.MipLevels;
            viewDesc.TextureCube.MostDetailedMip = 0;
        }
        else
        {
            viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;

            viewDesc.Texture2DArray.MostDetailedMip = 0;
            viewDesc.Texture2DArray.MipLevels = desc.MipLevels;

            viewDesc.Texture2DArray.FirstArraySlice = 0;
            viewDesc.Texture2DArray.ArraySize = (UINT)numFaces;
        }
    
        ID3D11ShaderResourceView* dxView = NULL;
        hr = m_device->CreateShaderResourceView(dxDstTexture, &viewDesc, &dxView);
        assert(SUCCEEDED(hr));

        DX11Texture* deviceTexture = DX11Texture::Create(m_device, setup.m_name, dxDstTexture, dxView, desc.Width, desc.Height, desc.MipLevels, Texture::CubeMap, textureFlags);

        delete[] result;

        return deviceTexture;
    }
    else
    {
        std::string filename = setup.m_filenames[0];

        // NO!!!!
        std::wstring wName;
        wName.assign(filename.begin(), filename.end()); // thanks http://blog.mijalko.com/2008/06/convert-stdstring-to-stdwstring.html

        for (std::wstring::iterator iter = wName.begin(); iter != wName.end(); ++iter)
            if (*iter == '\\')
                *iter = '/';

        LoadTextureResult result = LoadTexture(wName.c_str(), setup.m_forceLinear, setup.m_forceWICLoader, setup.m_stripPath);

        if (result.view)
        {
            D3D11_TEXTURE2D_DESC desc;
            PopulateDesc(result.resource, desc);

            // bit clunky this is in two places, promote to LoadResult? is LoadResult portable?
            // LoadResult_IsX2Bias is defined in Device.h, i think we should remove it and switch to Texture flags
            return DX11Texture::Create(m_device, filename, result.resource, result.view, desc.Width, desc.Height, desc.MipLevels, Texture::Texture2D, result.textureFlags);
        }

        return NULL;
    }
#endif
}

Texture* Device::CreateBackBufferRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    return m_backBuffer; // ok?
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, DeviceRenderTargetFormat format)
{
    DXGI_FORMAT dxFormat;
    bool applySRGB = true;

    switch (format)
    {
    case DeviceRenderTargetFormat_BackBufferCompatible:
        {
            D3D11_RENDER_TARGET_VIEW_DESC desc;
            m_backBuffer->m_renderTargetView->GetDesc(&desc);

            dxFormat = desc.Format;
        }
        break;

    case DeviceRenderTargetFormat_ARGB_Float:
        #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
        dxFormat = DXGI_FORMAT_R32G32B32A32_FLOAT;
        #else
        dxFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
        #endif
        break;

    case DeviceRenderTargetFormat_ARGB_U8:
    case DeviceRenderTargetFormat_ARGB_U8_Linear:
        dxFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
        applySRGB = (format != DeviceRenderTargetFormat_ARGB_U8_Linear);
        break;

    case DeviceRenderTargetFormat_R_Float:
        #ifdef DEVICE_USE_32BIT_FLOAT_TARGETS
        dxFormat = DXGI_FORMAT_R32_FLOAT;
        #else
        dxFormat = DXGI_FORMAT_R16_FLOAT;
        #endif
        break;

    case DeviceRenderTargetFormat_R_U8_Linear:
        dxFormat = DXGI_FORMAT_R8_UNORM;
        applySRGB = false; // there is no non-linear (SRGB) version
        break;

    default:
        assert(0);
        break;
    }

    if (applySRGB)
        dxFormat = SRGBiseFormat(dxFormat);

    return InternalCreateRenderTarget(debugName, width, height, dxFormat);
}

Texture* Device::InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, DXGI_FORMAT format, ID3D11Texture2D* existingTexture, bool existingIsBackBuffer)
{
    // Texture
    ID3D11Texture2D* dxDstTexture = existingTexture;
    HRESULT hr;
    UINT mipLevels = 1;

    if (existingTexture)
    {
        D3D11_TEXTURE2D_DESC desc;
        dxDstTexture->GetDesc(&desc);

        mipLevels = desc.MipLevels;
    }
    else
    {
        D3D11_TEXTURE2D_DESC desc;
        desc.Width = width;
        desc.Height = height;
        desc.MipLevels = mipLevels;
        desc.ArraySize = 1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = 0;

        hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
        assert(SUCCEEDED(hr));
    }

#ifdef DEBUG_USE_OBJECT_NAMES
    SetDebugObjectName(dxDstTexture, debugName.m_text);
#endif

    // SRV
    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    if (existingTexture && existingIsBackBuffer)
    {
        // back buffers aren't readable
    }
    else
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC srViewDesc;
        srViewDesc.Format = format;
        srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srViewDesc.TextureCube.MipLevels = mipLevels;
        srViewDesc.TextureCube.MostDetailedMip = 0;

        hr = m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
        assert(SUCCEEDED(hr));
    }

    // RTV
    D3D11_RENDER_TARGET_VIEW_DESC rtViewDesc;
    rtViewDesc.Format = format;
    rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    rtViewDesc.Texture2D.MipSlice = 0;

    ID3D11RenderTargetView* dxRenderTargetView = NULL;
    hr = m_device->CreateRenderTargetView(dxDstTexture, &rtViewDesc, &dxRenderTargetView);
    assert(SUCCEEDED(hr));

    // 
#ifdef DEBUG_USE_OBJECT_NAMES
    std::string name = debugName.m_text;
#else
    std::string name = "RenderTarget";
#endif

    DX11RenderTargetTexture* deviceTexture = DX11RenderTargetTexture::Create(m_device, name, dxDstTexture, dxShaderResourceView, dxRenderTargetView, format, width, height, Texture::RenderTarget, existingIsBackBuffer);
    return deviceTexture;
}

Texture* Device::CreateDepthBuffer(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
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
        m_device, debugName.m_text,
        dxDstTexture, 
        dxShaderResourceView, 
        dxDepthStencilView, dxDepthStencilViewReadOnly, 
        desc.Width, desc.Height, 
        Texture::DepthBuffer);
    return deviceTexture;
}

Material* Device::CreateMaterial(MaterialSetup& setup)
{
    MaterialSlots slots;
    setup.LoadTexturesInto(slots);

    return new DX11Material(this, setup, slots);
}

#if 0
void Device::CreateLoadTextureResult(LPCTSTR srcFile, struct D3D11_TEXTURE2D_DESC& baseDesc, std::vector<D3D11_SUBRESOURCE_DATA>& subArray, bool generateMips, Device::LoadTextureResult& result)
{
    HRESULT hr;

    // pad with generated mipmaps
    std::vector<uint8_t*> generatedMipMaps;
    if (generateMips)
    {
        uint8_t* prevImageBytes = (uint8_t*)subArray[0].pSysMem;
        size_t bytesPerPixel = subArray[0].SysMemPitch / baseDesc.Width;
        for (unsigned int currMip = 0; true; ++currMip)
        {
            unsigned int nextMip = currMip + 1;

            size_t currW = (baseDesc.Width >> currMip);
            size_t currH = (baseDesc.Height >> currMip);

            size_t nextW = (baseDesc.Width >> nextMip);
            size_t nextH = (baseDesc.Height >> nextMip);

            if (!nextW || !nextH)
                break;

            size_t pixelsNumBytes = nextW * nextH * bytesPerPixel;
            uint8_t* pixels = new uint8_t[pixelsNumBytes];

            // allocate a source texture and fill with prevImage
            D3D11_TEXTURE2D_DESC sourceDesc(baseDesc);
            sourceDesc.MipLevels = 1;
            sourceDesc.ArraySize = 1;
            sourceDesc.Width = (UINT)currW;
            sourceDesc.Height = (UINT)currH;

            D3D11_SUBRESOURCE_DATA sourceData;
            sourceData.pSysMem = prevImageBytes;
            sourceData.SysMemPitch = (UINT)subArray[0].SysMemPitch >> currMip;
            sourceData.SysMemSlicePitch = sourceData.SysMemPitch * (UINT)currH;

            ID3D11Texture2D* dxSourceTexture;
            hr = m_device->CreateTexture2D(&sourceDesc, &sourceData, &dxSourceTexture);
            assert(SUCCEEDED(hr));

            D3D11_SHADER_RESOURCE_VIEW_DESC sourceViewDesc;
            sourceViewDesc.Format = baseDesc.Format;
            sourceViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            sourceViewDesc.Texture2D.MipLevels = 1;
            sourceViewDesc.Texture2D.MostDetailedMip = 0;

            ID3D11ShaderResourceView* sourceView;
            hr = m_device->CreateShaderResourceView(dxSourceTexture, &sourceViewDesc, &sourceView);
            assert(SUCCEEDED(hr));

            Texture* sourceTexture = DX11Texture::Create(
                m_device, "tempSource", dxSourceTexture, sourceView, sourceDesc.Width, sourceDesc.Height, sourceViewDesc.Texture2D.MipLevels, Texture::Texture2D,
                result.textureFlags);

            // source sampler
            TextureSamplerSetup sourceTextureSetup;
            sourceTextureSetup.m_uAddressing = sourceTextureSetup.m_vAddressing = TextureSamplerSetup::Addressing_Clamp;
            TextureSampler* sourceSampler = CreateTextureSampler(sourceTextureSetup, sourceViewDesc.Texture2D.MipLevels);

            // create and set target
            DX11RenderTargetTexture* targetTexture = (DX11RenderTargetTexture*)InternalCreateRenderTarget(
                ResourceName("tempTarget"), (unsigned int)nextW, (unsigned int)nextH, baseDesc.Format);
            Texture* targets[] = { targetTexture };
            SetRenderTargets(&targets[0], ARRAY_SIZE(targets), NULL);

            // set source
            SetPixelShaderResource(0, sourceTexture, sourceSampler);

            // render it
            RenderFullScreenShader(FullScreenShader_Copy);

            // create a readable version
            Texture* targetTextureForReading = CreateStagingTextureToRead(targetTexture);
            CopyTexture(targetTexture, targetTextureForReading);

            // copy target to pixels
            UINT targetRowPitch, targetDepthPitch;
            void* targetBytes = Map(targetTextureForReading, 0, true, false, &targetRowPitch, &targetDepthPitch);

            uint8_t* rowSrc = (uint8_t*)targetBytes;
            uint8_t* rowDst = pixels;
            for (unsigned int y = 0; y < nextH; ++y)
            {
                memcpy(rowDst, rowSrc, nextW * bytesPerPixel);
                rowSrc += targetRowPitch;
                rowDst += nextW * bytesPerPixel;
            }

            Unmap(targetTextureForReading, 0);

            // release everything
            TextureManager::Free(targetTextureForReading);
            TextureManager::Free(targetTexture);

            TextureManager::Free(sourceTexture);
            delete sourceSampler;

            // create the sub-image
            D3D11_SUBRESOURCE_DATA targetSub;
            targetSub.pSysMem = pixels;
            targetSub.SysMemPitch = (UINT)subArray[0].SysMemPitch >> nextMip;
            targetSub.SysMemSlicePitch = (UINT)subArray[0].SysMemSlicePitch >> nextMip;

            // add to arrays
            subArray.push_back(targetSub);
            generatedMipMaps.push_back(pixels);

            // next mipmap
            prevImageBytes = pixels;
            baseDesc.MipLevels++;
        }
    }

    ID3D11Texture2D* dxTexture;
    hr = m_device->CreateTexture2D(&baseDesc, &subArray[0], &dxTexture);
    assert(SUCCEEDED(hr));

    SetDebugObjectName(dxTexture, srcFile);

    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
    viewDesc.Format = baseDesc.Format;
    viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    viewDesc.Texture2D.MipLevels = (UINT)baseDesc.MipLevels;
    viewDesc.Texture2D.MostDetailedMip = 0;

    result.resource = dxTexture;

    hr = m_device->CreateShaderResourceView(dxTexture, &viewDesc, &result.view);
    assert(SUCCEEDED(hr));

    // free up the mipmaps
    for (std::vector<uint8_t*>::const_iterator iter = generatedMipMaps.begin(); iter != generatedMipMaps.end(); ++iter)
        delete *iter;
}

const UINT CountBits(const UINT uint)
{
    UINT bits = 0;

    for (UINT mask = 1; mask; mask <<= 1)
        if (uint & mask)
            ++bits;

    return bits;
}

const bool ShouldGenerateMipMaps(const D3D11_TEXTURE2D_DESC& desc)
{
    return 
        (!IsCompressedFormat(desc.Format)) && // we can't write to compressed textures
        (desc.MipLevels == 1) && // no point if it already has mipmaps
        (desc.Width == desc.Height) && // hack: 
        (CountBits(desc.Width) == 1) && (CountBits(desc.Height) == 1); // hack: currently only works on ^2 textures
}

Device::LoadTextureResult Device::LoadTexture(LPCTSTR srcFile, const bool forceLinear, const bool forceWICLoader, const bool stripPath)
{
    Device::LoadTextureResult result;

    // TODO: do we need any custom code to force linear? what's going on with forceWICLoader?
    {
        const size_t bufferCount = 256;
        char filename[bufferCount];
        size_t numConverted;
        wcstombs_s(&numConverted, filename, srcFile, bufferCount);

        ImageLoader::LoadResult imageLoaderResult;
        bool ok = ImageLoader::Load(filename, 4, imageLoaderResult);
        assert(ok);

        if (imageLoaderResult.IsSNORM())
            result.textureFlags |= Texture::Flag_SNORM;

        DXGI_FORMAT format;
        switch (imageLoaderResult.format)
        {
        case ImageLoader::R8G8B8A8_UNORM:       format = DXGI_FORMAT_R8G8B8A8_UNORM;    break;
        case ImageLoader::R8G8B8A8_SNORM:       format = DXGI_FORMAT_R8G8B8A8_SNORM;    break;
        case ImageLoader::BC1_RGBA_UNORM_BLOCK: format = DXGI_FORMAT_BC1_UNORM;         break;
        case ImageLoader::BC3_UNORM_BLOCK:      format = DXGI_FORMAT_BC3_UNORM;         break;
        default: assert(false);
        }

        #ifdef USE_SRGB
        if (forceLinear == false)
            format = SRGBiseFormat(format);
        #endif

        D3D11_TEXTURE2D_DESC desc;
        desc.Width = (UINT)imageLoaderResult.width;
        desc.Height = (UINT)imageLoaderResult.height;
        desc.MipLevels = (UINT)imageLoaderResult.numMips;
        desc.ArraySize = (UINT)1;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = 0;

        // use provided bitmaps
        std::vector<D3D11_SUBRESOURCE_DATA> subArray;
        for (unsigned int mip = 0; mip < imageLoaderResult.numMips; ++mip)
        {
            const ImageLoader::LoadResult::MipData& mipData = imageLoaderResult.mipData[mip];
            D3D11_SUBRESOURCE_DATA sub;

            sub.pSysMem = imageLoaderResult.bytes + mipData.offset;
            sub.SysMemPitch = (UINT)mipData.rowPitch;
            sub.SysMemSlicePitch = (UINT)mipData.size;

            subArray.push_back(sub); // pretty sure we should increase MipLevels too
        }

        // generate mipmaps if necessary and finish up
        bool generateMipMaps = ShouldGenerateMipMaps(desc);
        CreateLoadTextureResult(srcFile, desc, subArray, generateMipMaps, result);
    }

    SetDebugObjectName(result.view, srcFile);

    return result;
}

void Device::PopulateDesc(ID3D11Resource* resource, D3D11_TEXTURE2D_DESC& desc)
{
    ID3D11Texture2D* texture2D = NULL;
    resource->QueryInterface<ID3D11Texture2D>(&texture2D);
    assert(texture2D);

    texture2D->GetDesc(&desc);

    texture2D->Release();
}
#endif

TextureSampler* Device::CreateTextureSampler(const class TextureSamplerSetup& samplerSetup, const size_t mipLevels)
{
    return DX11TextureSampler::Create(m_device, samplerSetup);
}

BlendState* Device::CreateBlendState(const ResourceName& debugName, const BlendStateSetup& setup)
{
    return DX11BlendState::Create(m_device, debugName, setup);
}

RasteriserState* Device::CreateRasteriserState(const ResourceName& debugName, const RasteriserStateSetup& setup)
{
    return DX11RasteriserState::Create(m_device, debugName, setup);
}

DepthStencilState* Device::CreateDepthStencilState(const ResourceName& debugName, const DepthStencilStateSetup& setup)
{
    return DX11DepthStencilState::Create(m_device, debugName, setup);
}

PipelineState* Device::CreatePipelineState(const ResourceName& resourceName, const PipelineStateSetup& setup)
{
    return new DX11PipelineState(this, resourceName, setup);
}

void Device::SetPipelineState(PipelineState* pipelineState)
{
    DX11PipelineState* devicePipelineState = (DX11PipelineState*)pipelineState;
    assert(devicePipelineState);
    devicePipelineState->Set(this, m_immediateContext);
}

RenderPass* Device::CreateRenderPass(const ResourceName& debugName, const RenderPassSetup& renderPassSetup)
{
    return new DX11RenderPass(renderPassSetup);
}

void Device::BeginPass(RenderPass* renderPass)
{
    DX11RenderPass* deviceRenderPass = (DX11RenderPass*)renderPass;
    deviceRenderPass->Begin(this);
}

void Device::EndPass(RenderPass* renderPass)
{
    DX11RenderPass* deviceRenderPass = (DX11RenderPass*)renderPass;
    deviceRenderPass->End(this);
}

void Device::Attach()
{
    PassChain::StaticAttach(this);
}

void Device::Detach()
{
    PassChain::StaticDetach();
}

// semantics: https://msdn.microsoft.com/en-us/library/windows/desktop/bb509647(v=vs.85).aspx
VertexLayout* Device::CreateLayout(const VertexLayoutSetup& setup, class ShaderCode* vertexShaderCode)
{
    return DX11VertexLayout::Create(m_device, setup, vertexShaderCode);
}

VertexBuffer* Device::CreateVertexBuffer(const ResourceName& debugName, const void* data, const UINT structSize, const UINT num, class VertexLayout* layout, const bool isDynamic)
{
    return DX11VertexBuffer::Create(m_device, debugName, data, num, layout, isDynamic);
}

IndexBuffer* Device::CreateIndexBuffer(const ResourceName& debugName, const void* data, const UINT num)
{
    return DX11IndexBuffer::Create(m_device, debugName, data, num);
}

ConstantBuffer* Device::CreateConstantBuffer(const ResourceName& debugName, const void* data, const UINT num, const bool isDynamic)
{
    return DX11ConstantBuffer::Create(m_device, debugName, data, num, isDynamic);
}

ShaderCode* Device::Compile(const ShaderCodeSetup& setup, LightingConfig* overrideLightingConfig, bool assertOnError)
{
    LightingConfig& lightingConfig = overrideLightingConfig ? *overrideLightingConfig : m_lightingConfig;
    ShaderDefineVector engineDefines;

    if (setup.HasDefine("LIGHTING"))
    {
        // apply engine-wide defines
        #ifdef DEFERRED_LIGHTING
        if (setup.HasDefine("PREVENT_DEFERRED_LIGHTING"))
            ; // workaround for ResourceParams::LoadFlags_ForceTransparent
        else
            AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING", "1");
        #endif

        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
        #endif

        #ifdef DEFERRED_LIGHTING_FLOAT_NORMALS
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_FLOAT_NORMALS", "1");
        #endif

        for (unsigned int i = 0, mask = 1; i < lightingConfig.m_numLights; ++i, mask <<= 1)
        {
            std::string define;
            define.append("APPLY_LIGHT_");

            if (lightingConfig.m_lightFlagsPoint & mask)
                define.append("POS_");
            else
                define.append("DIR_");

            char index[2];
            index[0] = '0' + i;
            index[1] = 0;
            assert(index[0] <= '9');
            define.append(index);

            AddShaderDefineToVector(engineDefines, define, "1");
        }
    }
    // else we'll assume it's something to be done after lighting (eg. debug rendering)

    return DX11ShaderCode::Create(m_device, setup, engineDefines, assertOnError);
}

VertexShader* Device::CreateVertexShader(ShaderCode* shaderCode, bool assertOnError)
{
    return DX11VertexShader::Create(m_device, shaderCode, assertOnError);
}

PixelShader* Device::CreatePixelShader(ShaderCode* shaderCode, bool assertOnError)
{
    return DX11PixelShader::Create(m_device, shaderCode, assertOnError);
}

void Device::RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef, LightingConfig* overrideLightingConfig)
{
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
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
    #endif
}

void* Device::Map(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
    return MapGenericBuffer(deviceBuffer);
}

void Device::Unmap(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceBuffer = (DX11VertexBuffer*)vertexBuffer;
    UnmapGenericBuffer(deviceBuffer);
}

void* Device::Map(ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    return MapGenericBuffer(deviceBuffer);
}

void Device::Unmap(ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceBuffer = (DX11ConstantBuffer*)constantBuffer;
    UnmapGenericBuffer(deviceBuffer);
}

void* Device::Map(Material* material, ShaderType shaderType, const size_t id)
{
    DX11Material* deviceMaterial = (DX11Material*)material;
    return deviceMaterial->Map(this, shaderType, id);
}

void Device::Unmap(Material* material, ShaderType shaderType, const size_t id)
{
    DX11Material* deviceMaterial = (DX11Material*)material;
    deviceMaterial->Unmap(this, shaderType, id);
}

void* Device::MapGenericBuffer(DX11Buffer* buffer)
{
    D3D11_MAPPED_SUBRESOURCE resource;
    HRESULT hr = m_immediateContext->Map(buffer->m_d3dBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &resource);
    assert(SUCCEEDED(hr));

    return resource.pData;
}

void Device::UnmapGenericBuffer(DX11Buffer* buffer)
{
    m_immediateContext->Unmap(buffer->m_d3dBuffer, 0);
}

// note: this doesn't do CopyTexture(), probably it should
Texture* Device::CreateStagingTextureToRead(Texture* srcTexture)
{
    HRESULT hres;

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

    Texture* dstTexture = DX11Texture::Create(m_device, name, dxDstTexture2D, NULL, desc.Width, desc.Height, desc.MipLevels, DX11Texture::Type_Readable, srcTexture->GetFlags());

    dxSrcTexture2D->Release();

    return dstTexture;
}

void* Device::Map(Texture* texture, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    assert(!read || texture->GetType() == DX11Texture::Type_Readable); // can only read from textures created from CreateStagingTextureToRead()

    DX11Texture* nativeTexture = (DX11Texture*)texture;
    ID3D11Resource* resource = nativeTexture->m_resource;

    return InternalMap(resource, lod, read, write, rowPitch, depthPitch);
}

void* Device::InternalMap(ID3D11Resource* resource, UINT lod, bool read, bool write, UINT* rowPitch, UINT* depthPitch)
{
    D3D11_MAP mapping = D3D11_MAP_READ_WRITE;
    if (read && !write)
        mapping = D3D11_MAP_READ; // only if DX11Texture::Type_Readable
    if (write && !read)
        mapping = D3D11_MAP_WRITE_DISCARD;

    D3D11_MAPPED_SUBRESOURCE mappedResource = { 0 };
    HRESULT hr = m_immediateContext->Map(resource, lod, mapping, 0, &mappedResource);
    assert(SUCCEEDED(hr));

    void* ret = mappedResource.pData;

    if (rowPitch)
        *rowPitch = mappedResource.RowPitch;

    if (depthPitch)
        *depthPitch = mappedResource.DepthPitch;

    return ret;
}

void Device::Unmap(Texture* texture, UINT lod)
{
    DX11Texture* nativeTexture = (DX11Texture*)texture;
    ID3D11Resource* resource = nativeTexture->m_resource;

    m_immediateContext->Unmap(resource, lod);
}

#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
void Device::AddPostProcess(PostProcess* postProcess, const int postProcessFlags, const int forcedIndex)
{
    m_effectStack->AddPostProcess(this, postProcess, postProcessFlags, forcedIndex);
}

void Device::RemovePostProcess(PostProcess* postProcess)
{
    m_effectStack->RemovePostProcess(this, postProcess);
}
#endif

Texture* Device::GetDepthStencilTexture() const
{
    return m_frameViewVars->m_depthStencilTexture;
}

Texture* Device::GetDeferredNormalsTexture() const
{
    return m_frameViewVars->m_deferredLighting->GetNormal();
}

#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
Texture* Device::GetTransparentPassTarget()
{
    return m_effectStack->GetHead(this);
}
#endif

DirectX::XMMATRIX Device::BuildWorldViewProjectionMatrix(const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    PerObjectVertexConstantBuffer cb;

    BuildPerObjectVertexConstantBuffer(&cb, worldMatrix, camera);

    return cb.m_worldViewProjection;
}

void Device::BeginFrame()
{
}

void Device::BeginView(ViewVars* customViewVars)
{
    m_frameViewVars = customViewVars ? customViewVars : &m_defaultViewVars;

    // cheeky fixup as data is non-const (we could copy data instead)
    if (customViewVars)
    {
        if (customViewVars->m_depthStencilTexture == NULL)
            customViewVars->m_depthStencilTexture = m_defaultViewVars.m_depthStencilTexture;
        if (customViewVars->m_deferredLighting == NULL)
            customViewVars->m_deferredLighting = m_defaultViewVars.m_deferredLighting;
    }
    else
    {
#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
        m_defaultViewVars.m_renderTargetTexture = m_effectStack->GetHead(this);
#endif
    }

#ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->SetupMainPass(m_frameViewVars->m_depthStencilTexture);
#else
    // set the render target as the back buffer
    assert(m_frameViewVars->m_depthStencilTexture);

#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
    Texture* head = m_effectStack->GetHead(this);
    Texture* mrt[] = { head };
    SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_frameViewVars->m_depthStencilTexture);
    ClearRenderTarget(head, NULL);
#endif

#endif

    ClearCurrentDepthStencil();

    // should these be in BeginFrame?
    Line::BeginFrame();
    Locators::BeginFrame();
    Text::BeginFrame();
    Sphere::BeginFrame();
}

void Device::SetCamera(Camera* camera)
{
    m_activeCamera = camera;

    Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetProjMatrix());
}

void Device::ClearRenderTarget(Texture* texture, float* clearColour4)
{
    assert(texture->GetType() == Texture::RenderTarget);

    if (clearColour4 == NULL)
        clearColour4 = s_clearColour;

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
        srgbClearColour4[0] = /*SRGBiseChannel*/(clearColour4[0]);
        srgbClearColour4[1] = /*SRGBiseChannel*/(clearColour4[1]);
        srgbClearColour4[2] = /*SRGBiseChannel*/(clearColour4[2]);
        srgbClearColour4[3] = clearColour4[3];
        clearColour4 = srgbClearColour4;
    }
#endif

    m_immediateContext->ClearRenderTargetView(dxTexture->m_renderTargetView, clearColour4);
}

void Device::ClearCurrentDepthStencil()
{
    m_immediateContext->ClearDepthStencilView(m_currentRenderTargets.m_depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}

void Device::SetVertexShader(VertexShader* shader)
{
    DX11VertexShader* deviceVertexShader = (DX11VertexShader*)shader;
    m_immediateContext->VSSetShader(deviceVertexShader->m_vertexShader, NULL, 0);
}

void Device::SetPixelShader(PixelShader* shader)
{
    DX11PixelShader* devicePixelShader = (DX11PixelShader*)shader;
    m_immediateContext->PSSetShader(devicePixelShader->m_pixelShader, NULL, 0);
}

void Device::SetVertexBuffer(VertexBuffer* vertexBuffer)
{
    DX11VertexBuffer* deviceVertexBuffer = (DX11VertexBuffer*)vertexBuffer;

    // https://msdn.microsoft.com/en-us/library/windows/desktop/bb205117(v=vs.85).aspx#Create_Input_Buffers
    UINT stride = deviceVertexBuffer->m_stride;
    UINT offset = 0;

    ID3D11Buffer* dxBuffer = deviceVertexBuffer->m_d3dBuffer;
    m_immediateContext->IASetVertexBuffers(
        0,              // the first input slot for binding
        1,              // the number of buffers in the array
        &dxBuffer,      // the array of vertex buffers
        &stride,        // array of stride values, one for each buffer
        &offset);       // array of offset values, one for each buffer

    // Set the input layout
    m_immediateContext->IASetInputLayout(deviceVertexBuffer->m_vertexLayout);
}

void Device::SetIndexBuffer(IndexBuffer* indexBuffer)
{
    DX11IndexBuffer* deviceIndexBuffer = (DX11IndexBuffer*)indexBuffer;

    m_immediateContext->IASetIndexBuffer(deviceIndexBuffer->m_d3dBuffer, DXGI_FORMAT_R32_UINT, 0);
}

void Device::SetVertexConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->VSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void Device::SetPixelConstantBuffer(const UINT slot, ConstantBuffer* constantBuffer)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->PSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void Device::SetTopology(DeviceTopology topology)
{
    D3D_PRIMITIVE_TOPOLOGY dxTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    switch(topology)
    {
    case DeviceTopology_Points:   dxTopology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;      break;
    case DeviceTopology_TriList:  dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;   break;
    case DeviceTopology_TriStrip: dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;  break;
    case DeviceTopology_LineList: dxTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;       break;
    default:                      assert(0);                                          break;
    }
    m_immediateContext->IASetPrimitiveTopology(dxTopology);
}

void Device::SetPerViewConstants()
{
    Camera* camera = GetCamera();

    {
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
    #endif
}

// https://books.google.co.uk/books?id=KfrRBQAAQBAJ&pg=PA526&lpg=PA526&dq=calculate+scissor+rect+for+light&source=bl&ots=PPCNJNY2mc&sig=_bJBi7CEUFLl8RJitbVTOJRNRU0&hl=en&sa=X&ved=0ahUKEwjxhbzB0a_RAhVGcRQKHSqvBSgQ6AEIKTAC#v=onepage&q=calculate%20scissor%20rect%20for%20light&f=false
// aka https://searchcode.com/codesearch/view/10329912/
// however, http://gamedevs.org/uploads/deferred-shading-tutorial.pdf does look more promising
D3D11_RECT Device::CalcScissorRect(const DirectX::XMFLOAT3& posVS, float radius)
{
    Camera* camera = GetCamera();
    float zNear = camera->GetZNear();
    float zFar = camera->GetZFar();

    const DirectX::XMMATRIX& proj = camera->GetProjMatrix();

    DirectX::XMFLOAT4 centreVS = DirectX::XMFLOAT4(posVS.x, posVS.y, posVS.z, 1.0f);

    // find extents of sphere
    DirectX::XMFLOAT4 lVS(centreVS);
    DirectX::XMFLOAT4 rVS(centreVS);
    DirectX::XMFLOAT4 tVS(centreVS);
    DirectX::XMFLOAT4 bVS(centreVS);

    lVS.x -= radius;
    rVS.x += radius;
    tVS.y += radius;
    bVS.y -= radius;

    // for each of these points, determine if the (unsigned) larger is on the near or far plane and choose appropriately.
    // (when we perspective project the shape (imagine for a cube) the screen space extents differ at the near and far planes.
    // eg. a 3d cube wholy on the left hand side of the screen will have a larger x on the right hand side at the far plane than at the near plane)
    lVS.z = (lVS.x < 0.0f) ? (lVS.z - radius) : (lVS.z + radius);
    rVS.z = (rVS.x < 0.0f) ? (rVS.z + radius) : (rVS.z - radius);
    tVS.z = (tVS.y < 0.0f) ? (tVS.z + radius) : (tVS.z - radius);
    bVS.z = (bVS.y < 0.0f) ? (bVS.z - radius) : (bVS.z + radius);

    // z clip plane clamp
    lVS.z = std::min(std::max(lVS.z, zNear), zFar);
    rVS.z = std::min(std::max(rVS.z, zNear), zFar);
    tVS.z = std::min(std::max(tVS.z, zNear), zFar);
    bVS.z = std::min(std::max(bVS.z, zNear), zFar);

    // convert to clipspace using (just the fov from) perspective transform
    float lCS = lVS.x * proj.r[0].m128_f32[0] / lVS.z;
    float rCS = rVS.x * proj.r[0].m128_f32[0] / rVS.z;
    float tCS = tVS.y * proj.r[1].m128_f32[1] / tVS.z;
    float bCS = bVS.y * proj.r[1].m128_f32[1] / bVS.z;

    // 2d clip space clamp
    lCS = std::min(std::max(lCS, -1.0f), 1.0f);
    rCS = std::min(std::max(rCS, -1.0f), 1.0f);
    tCS = std::min(std::max(tCS, -1.0f), 1.0f);
    bCS = std::min(std::max(bCS, -1.0f), 1.0f);

    // convert to screen coordinates (ie. 0..1)
    float lSS = lCS * 0.5f + 0.5f;
    float rSS = rCS * 0.5f + 0.5f;
    float tSS = tCS * 0.5f + 0.5f;
    float bSS = bCS * 0.5f + 0.5f;

    // flip Y
    tSS = 1.0f - tSS;
    bSS = 1.0f - bSS;

    // scale up to screen coordinates
    float w = (float)(m_viewportRect.right - m_viewportRect.left);
    float h = (float)(m_viewportRect.bottom - m_viewportRect.top);

    lSS *= w;
    rSS *= w;
    tSS *= h;
    bSS *= h;

    // finally, convert to integers and fill structure
    D3D11_RECT rect;
    rect.left =     (LONG)lSS + m_viewportRect.left;
    rect.right =    (LONG)rSS + m_viewportRect.left;
    rect.top =      (LONG)tSS + m_viewportRect.top;
    rect.bottom =   (LONG)bSS + m_viewportRect.top;

    return rect;
}

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light* lights, const size_t numLights, const LightingConfig* lightingConfig, const bool setScissorRect)
{
    ConstantBuffer* lightingPixelConstantBuffer = m_lightingPixelConstantBuffer;
    const bool useDebugs = 1;

    if (lightingConfig == NULL)
        lightingConfig = &m_lightingConfig;
    else if (lightingConfig->m_customConstantBuffer)
        lightingPixelConstantBuffer = lightingConfig->m_customConstantBuffer;

    assert(numLights == lightingConfig->m_numLights); // TODO: ultimately we could fill remainder (currently only done in Scene::SetSceneLights)

    D3D11_RECT scissorRect;
    {
        ConstantBufferMapHelper<LightingPixelConstantBuffer> pixel(this, lightingPixelConstantBuffer);
        LightingPixelConstantBuffer* cb = pixel.GetData();

        Camera* camera = GetCamera();

        DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
        viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

        // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
        float zNear = camera->GetZNear();
        float zFar = camera->GetZFar();

        cb->m_depthPlanes.x = zFar / (zFar - zNear);
        cb->m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

        cb->m_specPowerRange.x = s_specPowerRangeMin;
        cb->m_specPowerRange.y = s_specPowerRangeMax;

        cb->m_ambient = SRGBiseColour(ambient);

        for (unsigned int i = 0, mask = 1; i < lightingConfig->m_numLights; ++i, mask <<= 1)
        {
            const Light& srcLight = lights[i];
            LightData& dstLightData = cb->m_lights[i];

            assert(srcLight.m_isPoint == ((lightingConfig->m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

            if (srcLight.m_isPoint)
            {
                // transform position to view space
                DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&srcLight.m_vector);
                pos = DirectX::XMVector3TransformCoord(pos, camera->GetViewMatrix());
                DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, pos);

                scissorRect = CalcScissorRect(dstLightData.m_lightPosDir, lights[i].m_radius);

                dstLightData.m_lightInvRadiusSquare = 1.0f / (srcLight.m_radius * srcLight.m_radius);
            }
            else
            {
                DirectX::XMVECTOR vec = DirectX::XMLoadFloat3(&srcLight.m_vector);
                vec = DirectX::XMVector3Normalize(vec);

                if (srcLight.m_worldSpaceDirectional)
                    vec = DirectX::XMVector3TransformCoord(vec, viewMatrixRotation);

                DirectX::XMStoreFloat3(&dstLightData.m_lightPosDir, vec);
            }

            dstLightData.m_lightColour = SRGBiseColour(lights[i].m_colour);

            #ifdef LIGHT_RENDER_MARKERS
            DebugRenderLight(srcLight, camera);
            #endif
        }
    }
    SetPixelConstantBuffer(PixelConstantBufferID_Lighting, lightingPixelConstantBuffer);

    if (setScissorRect)
    {
        assert(lightingConfig->m_numLights == 1);

        if (lightingConfig->m_lightFlagsPoint == 1)
            m_immediateContext->RSSetScissorRects(1, &scissorRect);
        else
            SetDefaultScissor();
    }
}

void Device::DebugRenderLight(const Light& light, Camera* camera)
{
    // calculate world matrix for light
    DirectX::XMMATRIX worldMatrix;

    if (light.m_isPoint)
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&light.m_vector);
        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        if (light.m_debugRenderflags & Light::DebugRenderFlags_Radius)
            Sphere::Queue(pos, light.m_radius, true);
    }
    else
    {
        DirectX::XMVECTOR pos = DirectX::XMLoadFloat3((DirectX::XMFLOAT3*)&light.m_vector);
        pos = DirectX::XMVector3Normalize(pos);

        float scale = 30.0f;
        DirectX::XMMATRIX scaleMatrix = DirectX::XMMatrixScaling(scale, scale, scale);
        pos = DirectX::XMVector3TransformCoord(pos, scaleMatrix);

        worldMatrix = DirectX::XMMatrixTranslationFromVector(pos);

        // if it's a view space light
        if (light.m_worldSpaceDirectional == false)
        {
            // should probably consider making a getViewRotationMatrix available (and stored to avoid work)
            DirectX::XMMATRIX viewMatrixRotation = camera->GetViewMatrix();
            viewMatrixRotation.r[3] = DirectX::g_XMIdentityR3; // clear out the translation

            DirectX::XMMATRIX invViewMatrixRotation = DirectX::XMMatrixInverse(NULL, viewMatrixRotation);
            worldMatrix *= invViewMatrixRotation;
        }
    }

    // output using debug mechanisms
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Locator)
        Locators::Queue(worldMatrix);

    #ifdef LIGHT_STORE_NAME
    if (light.m_debugRenderflags & Light::DebugRenderFlags_Name)
    {
        DirectX::XMFLOAT4 colour;
        colour.x = light.m_colour.x;
        colour.y = light.m_colour.y;
        colour.z = light.m_colour.z;
        colour.w = 1.0f;

        Text::Render3D(light.GetName(), worldMatrix.r[3], colour);
    }
    #endif
}

void Device::SetDefaultScissor()
{
    m_immediateContext->RSSetScissorRects(1, &m_viewportRect);
}

void Device::SetDeferredLights(const Light* lights, const size_t numLights)
{
#ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->SetDeferredLights(lights, numLights);
#endif
}

void Device::RestoreGlobalLightingConstantBuffer()
{
    SetPixelConstantBuffer(PixelConstantBufferID_Lighting, m_lightingPixelConstantBuffer);
}

// TODO: this is excessive, we can split object from view/proj at the cost of an extra multiply in the vertex shader
void Device::BuildPerObjectVertexConstantBuffer(PerObjectVertexConstantBuffer* cb, const DirectX::XMMATRIX& worldMatrix, Camera* camera)
{
    cb->m_world =
        XMMatrixTranspose(worldMatrix);

    cb->m_worldView =
        XMMatrixTranspose(
            worldMatrix *
            camera->GetViewMatrix());

    cb->m_worldViewProjection =
        XMMatrixTranspose(
            worldMatrix *
            camera->GetViewMatrix() *
            camera->GetProjMatrix());
}

void Device::TransitionTextureForWrite(Texture* texture)
{
}

void Device::SetObjectRenderData(const ObjectRenderData& renderData)
{
    m_worldMatrix = renderData.m_worldMatrix;

    Camera* camera = GetCamera();

    {
        ConstantBufferMapHelper<PerObjectVertexConstantBuffer> vertex(this, m_perObjectVertexConstantBuffer);
        PerObjectVertexConstantBuffer* cb = vertex.GetData();
        BuildPerObjectVertexConstantBuffer(cb, m_worldMatrix, camera);
    }
    SetVertexConstantBuffer(VertexConstantBufferID_PerObjectGeneric, m_perObjectVertexConstantBuffer);

    {
        ConstantBufferMapHelper<PerObjectPixelConstantBuffer> pixel(this, m_perObjectPixelConstantBuffer);
        PerObjectPixelConstantBuffer* cb = pixel.GetData();
        cb->m_opacity = renderData.m_opacity;
    }
    SetPixelConstantBuffer(PixelConstantBufferID_PerObjectGeneric, m_perObjectPixelConstantBuffer);
}

void Device::ClearShaderResources()
{
    ID3D11ShaderResourceView* rtv[MaxRenderTargets];
    memset(&rtv, 0, sizeof(rtv));

    m_immediateContext->PSSetShaderResources(0, MaxRenderTargets, &rtv[0]);
}

void Device::SetVertexShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler)
{
    DX11Texture* nativeTexture = (DX11Texture*)texture;
    DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;

    m_immediateContext->VSSetShaderResources((UINT)slot, 1, &nativeTexture->m_shaderResourceView);
    m_immediateContext->VSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);
}

void Device::SetPixelShaderResource(const UINT slot, Texture* texture, TextureSampler* sampler)
{
    if (texture == NULL)
    {
        texture = m_nullTexture;
        sampler = m_nullSampler;
    }

    DX11Texture* nativeTexture = (DX11Texture*)texture;
    DX11TextureSampler* nativeSampler = (DX11TextureSampler*)sampler;

    m_immediateContext->PSSetShaderResources((UINT)slot, 1, &nativeTexture->m_shaderResourceView);
    m_immediateContext->PSSetSamplers((UINT)slot, 1, &nativeSampler->m_samplerState);
}

void Device::SetShaderResources(ShaderType shaderType, ID3D11ShaderResourceView* const* srvs, ID3D11SamplerState* const* samplers, const UINT num)
{
    switch (shaderType)
    {
    case ShaderType_Vert:
        m_immediateContext->VSSetShaderResources((UINT)0, num, srvs);
        m_immediateContext->VSSetSamplers((UINT)0, num, samplers);
        break;
    case ShaderType_Frag:
        m_immediateContext->PSSetShaderResources((UINT)0, num, srvs);
        m_immediateContext->PSSetSamplers((UINT)0, num, samplers);
        break;
    default:
        assert(false);
    }
}

void Device::SetMaterial(Material* material)
{
    DX11Material* deviceMaterial = (DX11Material*)material;
    assert(deviceMaterial);

    deviceMaterial->Set(this);
}

void Device::PushBlendState(BlendState* state)
{
    DX11BlendState* deviceState = (DX11BlendState*)state;

    m_blendStateStack.push_back(state);
    m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);
}

void Device::PopBlendState()
{
    m_blendStateStack.pop_back();

    assert(m_blendStateStack.size());
    BlendState* state = m_blendStateStack.back();
    DX11BlendState* deviceState = (DX11BlendState*)state;

    m_immediateContext->OMSetBlendState(deviceState->m_state, NULL, 0xffffffff);
}

void Device::PushRasteriserState(RasteriserState* state)
{
    DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

    m_rasteriserStateStack.push_back(state);
    m_immediateContext->RSSetState(deviceState->m_state);
}

void Device::PopRasteriserState()
{
    m_rasteriserStateStack.pop_back();

    assert(m_rasteriserStateStack.size());
    RasteriserState* state = m_rasteriserStateStack.back();
    DX11RasteriserState* deviceState = (DX11RasteriserState*)state;

    m_immediateContext->RSSetState(deviceState->m_state);
}

void Device::PushDepthStencilState(DepthStencilState* state, unsigned int stencilRef)
{
    DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state;

    DepthStencilStateAndStencilRef data;
    data.m_state = state;
    data.m_stencilRef = stencilRef;
    m_depthStencilStateStack.push_back(data);

    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, stencilRef);
}

void Device::PopDepthStencilState()
{
    m_depthStencilStateStack.pop_back();

    assert(m_depthStencilStateStack.size());

    DepthStencilStateAndStencilRef& state = m_depthStencilStateStack.back();
    DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state.m_state;
    UINT stencilRef = state.m_stencilRef;

    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, state.m_stencilRef);
}

void Device::PushDebugEvent(const char* text)
{
    if (m_annotation)
    {
        const size_t bufferCount = 256;
        wchar_t buffer[bufferCount];
        size_t numConverted;
        mbstowcs_s(&numConverted, buffer, text, bufferCount);

        m_annotation->BeginEvent(buffer);
    }

    #ifdef DEBUG_USE_DEBUG_MARKER_VECTOR
    m_debugMarkers.push_back(text);
    #endif
}

void Device::PopDebugEvent()
{
    if (m_annotation)
        m_annotation->EndEvent();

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

void Device::Draw(UINT vertexCount, UINT startVertexLocation)
{
    m_immediateContext->Draw(vertexCount, startVertexLocation);
}

void Device::DrawIndexed(UINT vertexCount, UINT startIndexLocation, UINT baseVertexLocation)
{
    m_immediateContext->DrawIndexed(vertexCount, startIndexLocation, baseVertexLocation);
}

void Device::DrawUnitSphere(const DirectX::XMMATRIX matrix)
{
    m_noGBufferUnitSphere->Render(this, matrix);
}

void Device::CopyTexture(Texture* src, Texture* dst)
{
    DX11Texture* dxDst = (DX11Texture*)dst;
    DX11Texture* dxSrc = (DX11Texture*)src;

    assert(dst->GetType() == Texture::RenderTarget || dst->GetType() == DX11Texture::Type_Readable);

    m_immediateContext->CopyResource(dxDst->m_resource, dxSrc->m_resource);
}

void Device::ApplyDeferredLighting()
{
#ifdef DEFERRED_LIGHTING
    m_frameViewVars->m_deferredLighting->ApplyLighting(
        m_frameViewVars->m_renderTargetTexture,
        m_frameViewVars->m_depthStencilTexture);
#endif
}

void Device::EndView()
{
}

void Device::DebugRender()
{
#ifdef INCOMPATIBLE_LEGACY_POST_PROCESS
    m_effectStack->Render(this); // TODO: this is not a good place for this
#endif

    // render anything which should happen after the deferred render (eg. debug things)
    {
        ScopedDebugEvent overlay(this, "Debug overlay");

        // TODO: possibly SetRenderTargets() should ALWAYS do this?
        ClearShaderResources();

        // explicitly set back buffer and depth stencil
        Texture* mrt[] = { m_backBuffer };
        SetRenderTargets(mrt, ARRAY_SIZE(mrt), m_mainDepthStencilTexture);

        //PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

        Line::RenderAll();
        Locators::RenderAll();
        Text::RenderAll();

        PushRasteriserState(m_wireframeRasteriserState);
        Sphere::RenderAll();
        PopRasteriserState();

        //PopDepthStencilState();
    }
}

void Device::Present(bool isQuitting)
{
#ifdef NDEBUG
#else
    if (m_depthStencilStateStack.size() != 1)
    {
        char buf[256];
        for (std::vector<DepthStencilStateAndStencilRef>::const_iterator iter = m_depthStencilStateStack.begin(); iter != m_depthStencilStateStack.end(); ++iter)
        {
            const DepthStencilStateAndStencilRef& ref = *iter;
            DepthStencilState* state = ref.m_state;
            DX11DepthStencilState* dxState = (DX11DepthStencilState*)state;

            GetDebugObjectName(dxState->m_state, buf, sizeof(buf));
        }
        assert(false);
    }
#endif


#ifdef DEBUG_DISABLE_FPS_CAP
    m_swapChain->Present(0, 0);
#else
    m_swapChain->Present(1, 0);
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

size_t Device::GetSwapChainLength() const
{
    return 1U;
}
