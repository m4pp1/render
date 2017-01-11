// TOOO: should break context stuff out into own class, per d3d abstraction?

#include "stdafx.h"
#include "Device.h"
#include "Camera.h"
#include "DX11/Buffer/DX11VertexBuffer.h"
#include "DX11/Buffer/DX11IndexBuffer.h"
#include "DX11/Buffer/DX11ConstantBuffer.h"
#include "DX11/Texture/DX11Texture.h"
#include "DX11/Texture/DX11RenderTargetTexture.h"
#include "DX11/Texture/DX11DepthStencilTexture.h"
#include "DX11/Texture/DX11TextureSampler.h"
#include "DX11/DX11ShaderCode.h"
#include "DX11/DX11VertexShader.h"
#include "DX11/DX11PixelShader.h"
#include "DX11/State/DX11BlendState.h"
#include "DX11/State/DX11RasteriserState.h"
#include "DX11/State/DX11DepthStencilState.h"
#include "DX11/DX11Material.h"
#include "Material/MaterialManager.h"
#include "Material/Material.h"
#include "Texture/TextureManager.h"
#include "Texture/Texture.h"
#include "State/BlendState.h"
#include "DebugUtil/Locators.h"
#include "DebugUtil/Text.h"
#include "DebugUtil/Line.h"
#include "DebugUtil/Sphere.h"
#include "DebugUtil/Options/DeviceOptions.h"
#include "Resources/Resources.h"
#include "Light/Light.h"
#include "Mesh/UnitSphere.h"

#include "contrib/DirectXTex/src/WICTextureLoader.h" // something portable accross win7 to win10 which also supports jpg
#include "contrib/DirectXTex/src/DirectXTex.h"

#pragma comment(lib, "D3D11.lib")

const bool DeviceDebug_ReportLeaks = 1;

Device* Device::sm_device = NULL;
float g_clearColour[4] = { 0, 0.2f, 0.4f, 1.0f };

Device::Device(HWND hWnd, const unsigned int width, const unsigned int height, const LightingConfig& lightingConfig)
    :   m_width(width)
    ,   m_height(height)
    ,   m_lightingConfig(lightingConfig)
    ,   m_activeCamera(NULL)
    ,   m_depthStencilTexture(NULL)
    ,   m_annotation(NULL)
{
    assert(!sm_device);
    sm_device = this;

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
    #ifdef DEFERRED_LIGHTING
    CreateDeferredResources();
    #endif
    #ifdef ANTI_ALIAS
    CreateAntiAliasResources();
    m_defaultTargetView = m_targetLighting->m_renderTargetView;
    #else
    m_defaultTargetView = m_backBuffer;
    #endif

    SetDefaultTargets();

    m_materialManager = new MaterialManager;
    m_textureManager = new TextureManager;
    Resources::Init();

    Locators::Init(this);
    Text::Init(this);
    Line::Init(this);
    Sphere::Init(this);
    
    const int SphereSubdiv = 8;
    m_noGBufferUnitSphere = new UnitSphere(this, SphereSubdiv, SphereSubdiv, true, false);
}

Device::~Device()
{
    delete m_noGBufferUnitSphere;

    Sphere::Done();
    Line::Done();
    Text::Done();
    Locators::Done();

    #ifdef ANTI_ALIAS
    DestroyAntiAliasResources();
    #endif

    #ifdef DEFERRED_LIGHTING
    DestroyDeferredResources();
    #endif

    Resources::Done();
    delete m_textureManager;
    delete m_materialManager;

    // CreateDefaultBlendState
    assert(m_blendStateStack.size() == 1);
    delete m_defaultBlendState;

    // CreateDefaultRasterizerState
    assert(m_rasteriserStateStack.size() == 1);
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
    m_backBuffer->Release();

    // CreateDepthBuffer
    m_immediateContext->OMSetDepthStencilState(NULL, 0); // failed attempt to fix intref
    assert(m_depthStencilStateStack.size() == 1);
    delete m_depthStencilState;
    delete m_debugDepthStencilState;
    delete m_depthStencilTexture;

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
        debugDev->ReportLiveDeviceObjects(D3D11_RLDO_FLAGS (D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL));
        debugDev->Release();
    }
    #endif

    m_device->Release();

    assert(sm_device);
    sm_device = NULL;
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
#else
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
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
    m_depthStencilTexture = (DX11DepthStencilTexture*)CreateDepthBuffer(ResourceName("DefaultDepthBuffer"), m_width, m_height);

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

    // use the back buffer address to create the render target
    m_device->CreateRenderTargetView(backBuffer, NULL, &m_backBuffer);
    backBuffer->Release();
}

void Device::SetDefaultTargets()
{
    // set the render target as the back buffer
    assert(m_depthStencilTexture);
    InternalSetRenderTargets(1, &m_defaultTargetView, m_depthStencilTexture->m_depthStencilView);
}

void Device::SetRenderTargets(Texture** renderTargets, unsigned int numRenderTargets, Texture* depthStencil)
{
    static const int MaxRenderTargets = 4;
    ID3D11RenderTargetView* rtView[MaxRenderTargets];
    assert(numRenderTargets <= MaxRenderTargets);

    for (unsigned int i = 0; i < numRenderTargets; ++i)
    {
        assert(renderTargets[i]->GetType() == Texture::RenderTarget);
        DX11RenderTargetTexture* deviceTarget = (DX11RenderTargetTexture*)renderTargets[i];

        assert(deviceTarget);
        rtView[i] = deviceTarget->m_renderTargetView;
    }

    assert(depthStencil);
    assert(depthStencil->GetType() == Texture::DepthBuffer);
    DX11DepthStencilTexture* deviceDepthStencil = (DX11DepthStencilTexture*)depthStencil;

    InternalSetRenderTargets(numRenderTargets, &rtView[0], deviceDepthStencil->m_depthStencilView);
}

void Device::InternalSetRenderTargets(UINT numViews, ID3D11RenderTargetView *const *ppRenderTargetViews, ID3D11DepthStencilView *pDepthStencilView)
{
    m_currentRenderTargets.m_numTargets = numViews;
    memcpy(m_currentRenderTargets.m_rtView, ppRenderTargetViews, sizeof(ID3D11RenderTargetView*) * numViews);
    m_currentRenderTargets.m_depthStencilView = pDepthStencilView;

    m_immediateContext->OMSetRenderTargets(numViews, ppRenderTargetViews, pDepthStencilView); // only this should directly call OMSetRenderTargets() or Clear() won't work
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

    m_immediateContext->RSSetViewports(1, &viewport);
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
    PushRasteriserState(m_defaultRasteriserState);
}

void Device::CreateDefaultBlendState()
{
    BlendStateSetup defaultBlendState;
    m_defaultBlendState = CreateBlendState(ResourceName("defaultBS"), defaultBlendState);
    PushBlendState(m_defaultBlendState);
}

Texture* Device::CreateTexture(const std::string& filename, const bool isCubeMap)
{
    if (isCubeMap)
    {
        const unsigned int numFaces = 6;

        const char* axisNames[] = // order from https://msdn.microsoft.com/en-us/library/windows/desktop/ff476906(v=vs.85).aspx
        {
            "posx",
            "negx",
            "posy",
            "negy",
            "posz",
            "negz",
        };
        assert(sizeof(axisNames) / sizeof(axisNames[0]) == numFaces);

        const char* ext = strrchr(filename.c_str(), '.');
        assert(ext);

        std::string baseName(filename);
        baseName.resize(ext - filename.c_str());

        ID3D11ShaderResourceView* view[numFaces];
        D3D11_TEXTURE2D_DESC firstFaceDesc;

        for (unsigned int i = 0; i < numFaces; ++i)
        {
            std::string sideName(baseName);
            sideName.append("-");
            sideName.append(axisNames[i]);
            sideName.append(ext);

            std::wstring wName;
            wName.assign(sideName.begin(), sideName.end());

            view[i] = LoadTexture(wName.c_str());
            assert(view[i]);

            if (i == 0)
            {
                PopulateDesc(view[i], firstFaceDesc);
            }
            else
            {
                D3D11_TEXTURE2D_DESC desc;
                PopulateDesc(view[i], desc);
                assert(desc.Width == firstFaceDesc.Width);
                assert(desc.Height == firstFaceDesc.Height);
            }
        }

        D3D11_TEXTURE2D_DESC desc;
        desc.Width = firstFaceDesc.Width;
        desc.Height = firstFaceDesc.Height;
        desc.MipLevels = firstFaceDesc.MipLevels;
        desc.ArraySize = numFaces;
        desc.Format = firstFaceDesc.Format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;

        ID3D11Texture2D* dxDstTexture;
        HRESULT hr = m_device->CreateTexture2D(&desc, NULL, &dxDstTexture);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(dxDstTexture, filename);

        for(unsigned int i = 0; i < numFaces; ++i)
        {
            ID3D11Resource* dxSrcResource = NULL;
            view[i]->GetResource(&dxSrcResource);
            assert(dxSrcResource);

            m_immediateContext->CopySubresourceRegion(
                dxDstTexture,
                i,
                0, 0, 0,
                dxSrcResource,
                0,
                NULL);

            dxSrcResource->Release();

            view[i]->Release();
        }

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
        viewDesc.Format = desc.Format;
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
        viewDesc.TextureCube.MipLevels = desc.MipLevels;
        viewDesc.TextureCube.MostDetailedMip = 0;

        ID3D11ShaderResourceView* dxView = NULL;
        hr = m_device->CreateShaderResourceView(dxDstTexture, &viewDesc, &dxView);
        assert(SUCCEEDED(hr));

        DX11Texture* deviceTexture = DX11Texture::Create(m_device, filename, dxView, desc.Width, desc.Height, Texture::CubeMap);

        dxDstTexture->Release();

        return deviceTexture;
    }
    else
    {
        std::wstring wName;
        wName.assign(filename.begin(), filename.end()); // thanks http://blog.mijalko.com/2008/06/convert-stdstring-to-stdwstring.html
        ID3D11ShaderResourceView* view = LoadTexture(wName.c_str());

        if (view)
        {
            D3D11_TEXTURE2D_DESC desc;
            PopulateDesc(view, desc);
            return DX11Texture::Create(m_device, filename, view, desc.Width, desc.Height, Texture::Texture2D);
        }

        return NULL;
    }
}

Texture* Device::CreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height)
{
    return InternalCreateRenderTarget(debugName, width, height, DXGI_FORMAT_R32G32B32A32_FLOAT);
}

Texture* Device::InternalCreateRenderTarget(const ResourceName& debugName, const unsigned int width, const unsigned int height, const DXGI_FORMAT format)
{
    // Texture
    D3D11_TEXTURE2D_DESC desc;
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = format;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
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
    srViewDesc.Format = desc.Format;
    srViewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srViewDesc.TextureCube.MipLevels = desc.MipLevels;
    srViewDesc.TextureCube.MostDetailedMip = 0;

    ID3D11ShaderResourceView* dxShaderResourceView = NULL;
    hr = m_device->CreateShaderResourceView(dxDstTexture, &srViewDesc, &dxShaderResourceView);
    assert(SUCCEEDED(hr));

    // RTV
    D3D11_RENDER_TARGET_VIEW_DESC rtViewDesc;
    rtViewDesc.Format = desc.Format;
    rtViewDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    rtViewDesc.Texture2D.MipSlice = 0;

    ID3D11RenderTargetView* dxRenderTargetView = NULL;
    hr = m_device->CreateRenderTargetView(dxDstTexture, &rtViewDesc, &dxRenderTargetView);
    assert(SUCCEEDED(hr));

    // 
    DX11RenderTargetTexture* deviceTexture = DX11RenderTargetTexture::Create(m_device, "RenderTarget", dxShaderResourceView, dxRenderTargetView, desc.Width, desc.Height, Texture::RenderTarget);
    dxDstTexture->Release();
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

    // 
    DX11DepthStencilTexture* deviceTexture = DX11DepthStencilTexture::Create(m_device, "DepthStencil", dxShaderResourceView, dxDepthStencilView, desc.Width, desc.Height, Texture::DepthBuffer);
    dxDstTexture->Release();
    return deviceTexture;
}

Material* Device::CreateMaterial(const MaterialSetup& setup)
{
    return new DX11Material(setup);
}

ID3D11ShaderResourceView* Device::LoadTexture(LPCTSTR srcFile)
{
    ID3D11ShaderResourceView* view;

    // most samples i have seem to try to load from full paths, generally the textures are in the same dir
    LPCTSTR lastSlash = wcsrchr(srcFile, L'/');
    if (lastSlash)
        srcFile = lastSlash + 1;

    // we could use D3DX11CreateShaderResourceViewFromFile(), but D3DX isn't in Windows8+
    // see https://msdn.microsoft.com/en-us/library/windows/desktop/ff476283(v=vs.85).aspx
    // which advises DirectXTK or DirectXText (the latter loads jpg)

    const wchar_t* tail = srcFile + wcslen(srcFile);
    if (wcslen(srcFile) > 4 && !wcscmp(tail - 4, L".tga"))
    {
        DirectX::ScratchImage scratch;
        DirectX::TexMetadata meta;
        HRESULT hr = DirectX::LoadFromTGAFile(srcFile, &meta, scratch);
        assert(SUCCEEDED(hr));

        D3D11_TEXTURE2D_DESC desc;
        desc.Width = (UINT)meta.width;
        desc.Height = (UINT)meta.height;
        desc.MipLevels = (UINT)meta.mipLevels;
        desc.ArraySize = (UINT)meta.arraySize;
        desc.Format = meta.format;
        desc.SampleDesc.Count = 1;
        desc.SampleDesc.Quality = 0;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = 0;
        desc.MiscFlags = 0;

        const int bpp = 32; // TODO: this shouldn't be hardcoded
        size_t rowPitch = (meta.width * bpp + 7) / 8;
        size_t imageSize = rowPitch * meta.height;

        D3D11_SUBRESOURCE_DATA sub;
        sub.pSysMem = scratch.GetPixels(); // not sure if this will work for mips
        sub.SysMemPitch = (UINT)rowPitch;
        sub.SysMemSlicePitch = (UINT)imageSize;

        ID3D11Texture2D* dxTexture;
        hr = m_device->CreateTexture2D(&desc, &sub, &dxTexture);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(dxTexture, srcFile);

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc;
        viewDesc.Format = meta.format;
        viewDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        viewDesc.Texture2D.MipLevels = (UINT)meta.mipLevels;
        viewDesc.Texture2D.MostDetailedMip = 0;

        hr = m_device->CreateShaderResourceView(dxTexture, &viewDesc, &view);
        assert(SUCCEEDED(hr));

        dxTexture->Release(); // View will keep a ref to the texture
    }
    else
    {
        ID3D11Resource* texture;

        HRESULT hr = DirectX::CreateWICTextureFromFile(
            m_device,
            srcFile,
            &texture,
            &view);
        assert(SUCCEEDED(hr));

        SetDebugObjectName(texture, srcFile);

        texture->Release(); // View will keep a ref to the texture
    }

    SetDebugObjectName(view, srcFile);

    return view;
}

void Device::PopulateDesc(ID3D11ShaderResourceView* view, D3D11_TEXTURE2D_DESC& desc)
{
    ID3D11Resource* resource = NULL;
    view->GetResource(&resource);
    assert(resource);

    ID3D11Texture2D* texture2D = NULL;
    resource->QueryInterface<ID3D11Texture2D>(&texture2D);
    assert(texture2D);

    texture2D->GetDesc(&desc);

    texture2D->Release();
    resource->Release();
}

TextureSampler* Device::CreateTextureSampler(const class TextureSamplerSetup& samplerSetup)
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
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING", "1");
        #endif

        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        AddShaderDefineToVector(engineDefines, "DEFERRED_LIGHTING_DEBUG_POS_BUFFER", "1");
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

void Device::RecompileShaders(VertexShader** vertexShaderRef, PixelShader** pixelShaderRef)
{
    #ifdef DEBUG_ALLOW_SHADER_REBUILD
    DX11VertexShader* deviceVertexShader = (DX11VertexShader*)*vertexShaderRef;
    DX11PixelShader* devicePixelShader = (DX11PixelShader*)*pixelShaderRef;

    VertexShader* vertexShader = NULL;
    PixelShader* pixelShader = NULL;

    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(deviceVertexShader->m_shaderCodeSetup, NULL, false));
    if (vertexShaderCode.get())
        vertexShader = CreateVertexShader(vertexShaderCode.get(), false);

    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(devicePixelShader->m_shaderCodeSetup, NULL, false));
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

// TODO: anything called BeginFrame() should really be called BeginView(), same applies to PerFrame stuff
void Device::BeginFrame()
{
#ifdef DEFERRED_LIGHTING
    SetupMainPass();
#endif

    Line::BeginFrame();
    Locators::BeginFrame();
    Text::BeginFrame();
    Sphere::BeginFrame();
}

void Device::Clear() // TODO: note this clears the CURRENT target AND depth
{
    // 1 is particularly for diffuse so we can have a clear colour
    // but we also need it for spec.a otherwise the pow() makes -INF and we get NANs
    float clearColour[4] = { 0,0,0,1 };
    #ifdef DEFERRED_LIGHTING
    #else
    memcpy(clearColour, &g_clearColour, sizeof(g_clearColour));
    #endif

    for (unsigned int i = 0; i < m_currentRenderTargets.m_numTargets; ++i)
        m_immediateContext->ClearRenderTargetView(m_currentRenderTargets.m_rtView[i], clearColour); // D3DXCOLOR(rgba) should work?

    if (m_currentRenderTargets.m_depthStencilView) // hack?
        m_immediateContext->ClearDepthStencilView(m_currentRenderTargets.m_depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

    //Locators::Render(DirectX::XMMatrixIdentity());
    //Text::Render3D("Hello, world", DirectX::XMLoadFloat3(&DirectX::XMFLOAT3(0, 0, 0)));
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

void Device::SetVertexConstantBuffer(ConstantBuffer* constantBuffer, const UINT slot)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->VSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void Device::SetPixelConstantBuffer(ConstantBuffer* constantBuffer, const UINT slot)
{
    DX11ConstantBuffer* deviceConstantBuffer = (DX11ConstantBuffer*)constantBuffer;

    m_immediateContext->PSSetConstantBuffers(slot, 1, &deviceConstantBuffer->m_d3dBuffer);
}

void Device::SetTopology(Topology topology)
{
    D3D_PRIMITIVE_TOPOLOGY dxTopology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    switch(topology)
    {
    case Topology_Points:   dxTopology = D3D_PRIMITIVE_TOPOLOGY_POINTLIST;      break;
    case Topology_TriList:  dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;   break;
    case Topology_TriStrip: dxTopology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP;  break;
    case Topology_LineList: dxTopology = D3D_PRIMITIVE_TOPOLOGY_LINELIST;       break;
    default:                assert(0);                                          break;
    }
    m_immediateContext->IASetPrimitiveTopology(dxTopology);
}

void Device::SetCamera(Camera* camera)
{
    m_activeCamera = camera;

    Text::SetViewMatrix(camera->GetViewMatrix(), camera->GetPerspectiveMatrix());
}

void Device::SetPerFrameConstants()
{
    Camera* camera = GetCamera();

    ConstantBufferMapHelper<PerFrameVertexConstantBuffer> vertex(m_immediateContext, m_perFrameVertexConstantBuffer);
    {
        PerFrameVertexConstantBuffer* cb = vertex.Map();
        vertex.Unmap();
    }
    vertex.SetVertex(VertexConstantBufferID_PerFrame);

    ConstantBufferMapHelper<PerFramePixelConstantBuffer> pixel(m_immediateContext, m_perFramePixelConstantBuffer);
    {
        PerFramePixelConstantBuffer* cb = pixel.Map();

        cb->m_invView = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetViewMatrix()));

        pixel.Unmap();
    }
    pixel.SetPixel(VertexConstantBufferID_PerFrame);

    #ifdef DEFERRED_LIGHTING
    SetPerFrameDeferredConstants(camera);
    #endif
}

void Device::SetGlobalLights(const DirectX::XMFLOAT3& ambient, const Light** lights, const size_t numLights)
{
    InternalSetLights(ambient, lights, numLights, m_lightingConfig, false);
}

// https://books.google.co.uk/books?id=KfrRBQAAQBAJ&pg=PA526&lpg=PA526&dq=calculate+scissor+rect+for+light&source=bl&ots=PPCNJNY2mc&sig=_bJBi7CEUFLl8RJitbVTOJRNRU0&hl=en&sa=X&ved=0ahUKEwjxhbzB0a_RAhVGcRQKHSqvBSgQ6AEIKTAC#v=onepage&q=calculate%20scissor%20rect%20for%20light&f=false
// aka https://searchcode.com/codesearch/view/10329912/
// however, http://gamedevs.org/uploads/deferred-shading-tutorial.pdf does look more promising
D3D11_RECT Device::CalcScissorRect(const DirectX::XMFLOAT3& posVS, float radius)
{
    Camera* camera = GetCamera();
    float nearZ, farZ;
    camera->GetZExtents(nearZ, farZ);

    const DirectX::XMMATRIX& proj = camera->GetPerspectiveMatrix();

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
    lVS.z = min(max(lVS.z, nearZ), farZ);
    rVS.z = min(max(rVS.z, nearZ), farZ);
    tVS.z = min(max(tVS.z, nearZ), farZ);
    bVS.z = min(max(bVS.z, nearZ), farZ);

    // convert to clipspace using (just the fov from) perspective transform
    float lCS = lVS.x * proj.r[0].m128_f32[0] / lVS.z;
    float rCS = rVS.x * proj.r[0].m128_f32[0] / rVS.z;
    float tCS = tVS.y * proj.r[1].m128_f32[1] / tVS.z;
    float bCS = bVS.y * proj.r[1].m128_f32[1] / bVS.z;

    // 2d clip space clamp
    lCS = min(max(lCS, -1.0f), 1.0f);
    rCS = min(max(rCS, -1.0f), 1.0f);
    tCS = min(max(tCS, -1.0f), 1.0f);
    bCS = min(max(bCS, -1.0f), 1.0f);

    // convert to screen coordinates (ie. 0..1)
    float lSS = lCS * 0.5f + 0.5f;
    float rSS = rCS * 0.5f + 0.5f;
    float tSS = tCS * 0.5f + 0.5f;
    float bSS = bCS * 0.5f + 0.5f;

    // flip Y
    tSS = 1.0f - tSS;
    bSS = 1.0f - bSS;

    // scale up to screen coordinates
    lSS *= (float)GetWidth();
    rSS *= (float)GetWidth();
    tSS *= (float)GetHeight();
    bSS *= (float)GetHeight();

    // finally, convert to integers and fill structure
    D3D11_RECT rect;
    rect.left =     (LONG)lSS;
    rect.right =    (LONG)rSS;
    rect.top =      (LONG)tSS;
    rect.bottom =   (LONG)bSS;

    return rect;
}

void Device::InternalSetLights(const DirectX::XMFLOAT3& ambient, const Light** lights, const size_t numLights, const LightingConfig& lightingConfig, const bool setScissorRect)
{
    assert(numLights == lightingConfig.m_numLights); // TODO: ultimately we could fill remainder

    D3D11_RECT scissorRect;

    ConstantBufferMapHelper<LightingPixelConstantBuffer> pixel(m_immediateContext, m_lightingPixelConstantBuffer);
    {
        LightingPixelConstantBuffer* cb = pixel.Map();

        Camera* camera = GetCamera();

        cb->m_ambient = ambient;

        for (unsigned int i = 0, mask = 1; i < lightingConfig.m_numLights; ++i, mask <<= 1)
        {
            LightData& data = cb->m_lights[i];

            assert(lights[i]->m_isPoint == ((lightingConfig.m_lightFlagsPoint & mask) == mask)); // TODO: ultimately we could fill remainder

            if (lights[i]->m_isPoint)
            {
                // transform position to view space
                DirectX::XMVECTOR pos = DirectX::XMLoadFloat3(&lights[i]->m_vector);
                pos = DirectX::XMVector3TransformCoord(pos, camera->GetViewMatrix());
                DirectX::XMStoreFloat3(&data.m_lightPosDir, pos);

                scissorRect = CalcScissorRect(data.m_lightPosDir, lights[i]->m_radius);

                data.m_lightInvRadiusSquare = 1.0f / (lights[i]->m_radius * lights[i]->m_radius);
            }
            else
            {
                data.m_lightPosDir = lights[i]->m_vector;
            }

            data.m_lightColour = lights[i]->m_colour;
        }

        pixel.Unmap();
    }
    pixel.SetPixel(PixelConstantBufferID_Lighting);

    if (setScissorRect)
    {
        assert(lightingConfig.m_numLights == 1);

        if (lightingConfig.m_lightFlagsPoint == 1)
            m_immediateContext->RSSetScissorRects(1, &scissorRect);
        else
            SetDefaultScissor();
    }
}

void Device::SetDefaultScissor()
{
    D3D11_RECT rect;

    rect.left = 0;
    rect.right = GetWidth();
    rect.top = 0;
    rect.bottom = GetHeight();

    m_immediateContext->RSSetScissorRects(1, &rect);
}

void Device::SetDeferredLights(const Light* lights, const size_t numLights)
{
#ifdef DEFERRED_LIGHTING
    size_t numLightsClipped = min(numLights, DeferredData::MaxDeferredLights);
    
    memcpy(m_deferred.m_deferredLights, lights, sizeof(Light) * numLightsClipped);
    m_deferred.m_numDeferredLights = numLightsClipped;
#endif
}

void Device::SetPerObjectConstants(const DirectX::XMMATRIX& objectWorldMatrix)
{
    m_worldMatrix = objectWorldMatrix;

    Camera* camera = GetCamera();

    ConstantBufferMapHelper<PerObjectVertexConstantBuffer> vertex(m_immediateContext, m_perObjectVertexConstantBuffer);
    {
        PerObjectVertexConstantBuffer* cb = vertex.Map();
        cb->m_world = 
            XMMatrixTranspose(m_worldMatrix);
        cb->m_worldView =
            XMMatrixTranspose(
                m_worldMatrix *
                camera->GetViewMatrix());
        /*cb->m_worldViewProjection = DirectX::XMMatrixMultiply(m_worldMatrix,camera->GetViewMatrix());
        cb->m_worldViewProjection = DirectX::XMMatrixMultiply(cb->m_worldViewProjection, camera->GetPerspectiveMatrix());
        cb->m_worldViewProjection = XMMatrixTranspose(cb->m_worldViewProjection);*/
        cb->m_worldViewProjection =
            XMMatrixTranspose(
                m_worldMatrix *
                camera->GetViewMatrix() *
                camera->GetPerspectiveMatrix());

        vertex.Unmap();
    }
    vertex.SetVertex(VertexConstantBufferID_PerObjectGeneric);

    ConstantBufferMapHelper<PerObjectPixelConstantBuffer> pixel(m_immediateContext, m_perObjectPixelConstantBuffer);
    {
        PerObjectPixelConstantBuffer* cb = pixel.Map();
        pixel.Unmap();
    }
    pixel.SetPixel(VertexConstantBufferID_PerObjectGeneric);
}

void Device::SetMaterial(Material* material)
{
    assert(material);

    DX11Material* deviceMaterial = (DX11Material*)material;
    deviceMaterial->Set(m_immediateContext);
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

    m_depthStencilStateStack.push_back(state);
    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, stencilRef);
}

void Device::PopDepthStencilState()
{
    m_depthStencilStateStack.pop_back();

    assert(m_depthStencilStateStack.size());
    DepthStencilState* state = m_depthStencilStateStack.back();
    DX11DepthStencilState* deviceState = (DX11DepthStencilState*)state;

    m_immediateContext->OMSetDepthStencilState(deviceState->m_state, 1); // TODO: should push/pop stencilRef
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
}

void Device::PopDebugEvent()
{
    if (m_annotation)
        m_annotation->EndEvent();
}

Device::FullScreenQuadVertex Device::s_fullScreenQuadVertexBuffer[Device::FullScreenQuadVertex::Num] =
{
    //  m_position                  m_texCoord (nb. v is flipped)
    {   DirectX::XMFLOAT2(-1, -1),  DirectX::XMFLOAT2(0, 1) },
    {   DirectX::XMFLOAT2(-1,  1),  DirectX::XMFLOAT2(0, 0) },
    {   DirectX::XMFLOAT2( 1, -1),  DirectX::XMFLOAT2(1, 1) },
    {   DirectX::XMFLOAT2( 1,  1),  DirectX::XMFLOAT2(1, 0) },
};

#ifdef DEFERRED_LIGHTING
void Device::CreateDeferredResources()
{
    m_deferred.m_numDeferredLights = 0;

    m_deferred.m_targetDiffuse =  (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredDiffuse"),  m_width, m_height);
    m_deferred.m_targetSpecular = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredSpecular"), m_width, m_height);
    m_deferred.m_targetNormal =   (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredNormal"),   m_width, m_height);
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    m_deferred.m_targetPosition1 = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredPos1"), m_width, m_height);
    m_deferred.m_targetPosition2 = (DX11RenderTargetTexture*)CreateRenderTarget(ResourceName("DeferredPos2"), m_width, m_height);
    #endif

    m_deferred.m_lightingPixelConstantBuffer  = CreateConstantBuffer(std::string("lightingPCB"), NULL, sizeof(DeferredLightingPixelConstantBuffer), true);
    m_deferred.m_lightingVertexConstantBuffer = CreateConstantBuffer(std::string("lightingVCB"), NULL, sizeof(DeferredLightingVertexConstantBuffer), true);
    m_deferred.m_clearPixelConstantBuffer     = CreateConstantBuffer(std::string("clearPCB"), NULL, sizeof(ClearPixelConstantBuffer), true);

    TextureSamplerSetup samplerSetup;
    m_deferred.m_textureSampler = DX11TextureSampler::Create(m_device, samplerSetup);

    // create shaders & vertex buffer
    {
        ShaderCodeSetup vertexSetup(ShaderType_Vertex, "DeferredLightingVertex.hlsl", true);
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "DeferredLightingPixel.hlsl", true);

        vertexSetup.AddDefine("LIGHTING", "1");
        pixelSetup.AddDefine("LIGHTING", "1");

        vertexSetup.AddDefine("DIFFUSE_LIGHTING", "1");
        pixelSetup.AddDefine("DIFFUSE_LIGHTING", "1");

        vertexSetup.AddDefine("SPECULAR_LIGHTING", "1");
        pixelSetup.AddDefine("SPECULAR_LIGHTING", "1");

        std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(vertexSetup));

        VertexLayoutSetup layoutSetup;
        layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
        layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);
        std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(CreateLayout(layoutSetup, vertexShaderCode.get()));

        assert(layout->GetStructSize() == sizeof(FullScreenQuadVertex)); // nb. we'll fill in the data later

        m_deferred.m_lightingVertexShader = CreateVertexShader(vertexShaderCode.get());

        {
            LightingConfig& lightConfig = m_deferred.m_pixelShaderLightingConfig[DeferredData::LightingPixelShader_SingleDirectional];
            lightConfig.AddDirLight();

            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(pixelSetup, &lightConfig));
            m_deferred.m_lightingPixelShader[DeferredData::LightingPixelShader_SingleDirectional] = CreatePixelShader(pixelShaderCode.get());
        }

        {
            LightingConfig& lightConfig = m_deferred.m_pixelShaderLightingConfig[DeferredData::LightingPixelShader_SinglePoint];
            lightConfig.AddPointLight();

            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(pixelSetup, &lightConfig));
            m_deferred.m_lightingPixelShader[DeferredData::LightingPixelShader_SinglePoint] = CreatePixelShader(pixelShaderCode.get());
        }

        pixelSetup.AddDefine("AMBIENT_LIGHTING", "1");

        {
            m_deferred.m_pixelShaderLightingConfig[DeferredData::LightingPixelShader_Global] = m_lightingConfig;

            std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(pixelSetup));
            m_deferred.m_lightingPixelShader[DeferredData::LightingPixelShader_Global] = CreatePixelShader(pixelShaderCode.get());
        }


        m_deferred.m_lightingVertexBuffer = CreateVertexBuffer(ResourceName("LightingVB"), NULL, (UINT)layout->GetStructSize(), FullScreenQuadVertex::Num, layout.get(), true);
        assert(layout->GetStructSize() * FullScreenQuadVertex::Num == sizeof(s_fullScreenQuadVertexBuffer));
    }

    {
        ShaderCodeSetup pixelSetup(ShaderType_Pixel, "ClearPixelShader.hlsl", true);
        std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(pixelSetup));
        m_deferred.m_clearPixelShader = CreatePixelShader(pixelShaderCode.get());
    }

    DepthStencilStateSetup dsMainSetup;
    dsMainSetup.m_stencilWrite = true;
    m_deferred.m_mainSceneDepthStencilState = CreateDepthStencilState(ResourceName("DeferredMainRenderDSS"), dsMainSetup);

    DepthStencilStateSetup dsLightSetup;
    dsLightSetup.m_stencilTest = true;
    dsLightSetup.m_depthWrite = false;
    m_deferred.m_backgroundClearDepthStencilState = CreateDepthStencilState(ResourceName("BackgroundClearRenderDSS"), dsLightSetup);

    BlendStateSetup blendSetup;
    blendSetup.AdditiveBlend = true;
    m_deferred.m_additiveBlend = CreateBlendState(ResourceName("DeferredAdditiveBS"), blendSetup);
}

void Device::DestroyDeferredResources()
{
    delete m_deferred.m_additiveBlend;

    delete m_deferred.m_backgroundClearDepthStencilState;
    delete m_deferred.m_mainSceneDepthStencilState;

    delete m_deferred.m_lightingVertexBuffer;
    delete m_deferred.m_lightingVertexShader;
    for(unsigned int i = 0; i < DeferredData::num_LightingPixelShader; ++i)
        delete m_deferred.m_lightingPixelShader[i];

    delete m_deferred.m_textureSampler;

    delete m_deferred.m_lightingPixelConstantBuffer;
    delete m_deferred.m_lightingVertexConstantBuffer;

    delete m_deferred.m_clearPixelConstantBuffer;
    delete m_deferred.m_clearPixelShader;

    delete m_deferred.m_targetDiffuse;
    delete m_deferred.m_targetSpecular;
    delete m_deferred.m_targetNormal;
    #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
    delete m_deferred.m_targetPosition1;
    delete m_deferred.m_targetPosition2;
    #endif
}

void Device::SetPerFrameDeferredConstants(Camera* camera)
{
    m_deferred.m_lightingCamera = camera;

    float zNear, zFar;
    camera->GetZExtents(zNear, zFar);

    ConstantBufferMapHelper<DeferredLightingVertexConstantBuffer> vertex(m_immediateContext, m_deferred.m_lightingVertexConstantBuffer);
    {
        DeferredLightingVertexConstantBuffer* cb = vertex.Map();

        cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetPerspectiveMatrix()));

        vertex.Unmap();
    }

    ConstantBufferMapHelper<DeferredLightingPixelConstantBuffer> pixel(m_immediateContext, m_deferred.m_lightingPixelConstantBuffer);
    {
        DeferredLightingPixelConstantBuffer* cb = pixel.Map();

        // calculate values to restore z buffer depth to scene depth, see "ProjectionA = " in https://mynameismjp.wordpress.com/2010/09/05/position-from-depth-3/
        cb->m_depthPlanes.x = zFar / (zFar - zNear);
        cb->m_depthPlanes.y = (-zFar * zNear) / (zFar - zNear);

        cb->m_viewZ = zNear;

        cb->m_matInvProjection = DirectX::XMMatrixTranspose(DirectX::XMMatrixInverse(NULL, camera->GetPerspectiveMatrix()));

        pixel.Unmap();
    }

    ConstantBufferMapHelper<ClearPixelConstantBuffer> clearPixel(m_immediateContext, m_deferred.m_clearPixelConstantBuffer);
    {
        ClearPixelConstantBuffer* cb = clearPixel.Map();

        cb->m_clearColour = DirectX::XMLoadFloat4((DirectX::XMFLOAT4*)&g_clearColour);

        clearPixel.Unmap();
    }
}

// TODO: not a very clear function name
void Device::ClearShaderResources()
{
    ID3D11ShaderResourceView* rtv[4] = { NULL, NULL, NULL, NULL };
    m_immediateContext->PSSetShaderResources(0, 4, &rtv[0]);
}

void Device::SetupMainPass()
{
    PushDebugEvent("Deferred render");

    // SetMainPassDeferredTargets
    ClearShaderResources();

    Texture* mrt[] =
    { 
        m_deferred.m_targetDiffuse, 
        m_deferred.m_targetSpecular, 
        m_deferred.m_targetNormal,
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        m_deferred.m_targetPosition1,
        #endif
    };

    SetRenderTargets(mrt, sizeof(mrt) / sizeof(mrt[0]), m_depthStencilTexture);

    // push stencil state so we write S=1 wherever geometry is rendered
    PushDepthStencilState(m_deferred.m_mainSceneDepthStencilState, 0xff);
}

void Device::ApplyLighting()
{
    PopDepthStencilState();
    PopDebugEvent();
    PushDebugEvent("Deferred lighting");

    // set back buffer as target, but with NO depth buffer (as we'll be READING from that z buffer)
    ID3D11RenderTargetView* mrt[] =
    {
        m_defaultTargetView,
        #ifdef DEFERRED_LIGHTING_DEBUG_POS_BUFFER
        m_deferred.m_targetPosition2->m_renderTargetView,
        #endif
    };
    InternalSetRenderTargets(sizeof(mrt) / sizeof(mrt[0]), mrt, NULL);

    // clear the back buffer (techinically pointless, as we'll write every pixel)
    Clear();

    // setup source samplers
    DX11TextureSampler* deviceSampler = (DX11TextureSampler*)m_deferred.m_textureSampler;
    for(unsigned int i = 0; i < 4; i++)
        m_immediateContext->PSSetSamplers((UINT)i, 1, &deviceSampler->m_samplerState);

    // setup source textures (see DeferredLightingPixel.hlsl texture definitions)
    ID3D11ShaderResourceView* rtv[] =
    {
        m_deferred.m_targetDiffuse->m_shaderResourceView,
        m_deferred.m_targetSpecular->m_shaderResourceView,
        m_deferred.m_targetNormal->m_shaderResourceView,
        m_depthStencilTexture->m_shaderResourceView
    };
    m_immediateContext->PSSetShaderResources(0, sizeof(rtv) / sizeof(rtv[0]), &rtv[0]);

    // set constant buffers
    ConstantBufferMapHelper<LightingPixelConstantBuffer> lightVertexCB(m_immediateContext, m_deferred.m_lightingVertexConstantBuffer);
    lightVertexCB.SetVertex(0);

    ConstantBufferMapHelper<LightingPixelConstantBuffer> lightPixelCB(m_immediateContext, m_deferred.m_lightingPixelConstantBuffer);
    lightPixelCB.SetPixel(0);

    // setup vertex buffer (TODO: can we remove this and set it up on create, per antialias stuff)
    FullScreenQuadVertex* vertexBuffer = (FullScreenQuadVertex*)Map(m_deferred.m_lightingVertexBuffer);
    memcpy(vertexBuffer, s_fullScreenQuadVertexBuffer, sizeof(s_fullScreenQuadVertexBuffer));
    Unmap(m_deferred.m_lightingVertexBuffer);

    // set shaders and vertex buffer
    SetVertexShader(m_deferred.m_lightingVertexShader);
    SetPixelShader(m_deferred.m_lightingPixelShader[DeferredData::LightingPixelShader_Global]);
    SetVertexBuffer(m_deferred.m_lightingVertexBuffer);

    // render fullscreen quad (with uv coordinates calculated from view position)
    SetTopology(Device::Topology_TriStrip);

    {
        ScopedDebugEvent marker(this, "Global");

        Draw(4, 0);
    }

    // render additional lights
    {
        ScopedDebugEvent marker(this, "Deferred lights");

        const Light* currLight = &m_deferred.m_deferredLights[0];
        const Light* tailLight = &m_deferred.m_deferredLights[m_deferred.m_numDeferredLights];

        PushBlendState(m_deferred.m_additiveBlend);
        for (; currLight < tailLight; ++currLight)
        {
            DeferredData::LightingPixelShaders shader = currLight->m_isPoint ?
                DeferredData::LightingPixelShader_SinglePoint :
                DeferredData::LightingPixelShader_SingleDirectional;
            SetPixelShader(m_deferred.m_lightingPixelShader[shader]);

            InternalSetLights(DirectX::XMFLOAT3(0, 0, 0), &currLight, 1, m_deferred.m_pixelShaderLightingConfig[shader], true);
            Draw(4, 0);
        }
        PopBlendState();
    }

    SetDefaultScissor();

    //
    PopDebugEvent();

    // restore the zbuffer
    ClearShaderResources();
    SetDefaultTargets();

    // debug: clear pixels where S=0 (ie. anything we haven't written to during the main pass)
    PushDebugEvent("Clear unused background");

    ConstantBufferMapHelper<ClearPixelConstantBuffer> clearPixelCB(m_immediateContext, m_deferred.m_clearPixelConstantBuffer);
    clearPixelCB.SetPixel(0);
    SetPixelShader(m_deferred.m_clearPixelShader);

    PushDepthStencilState(m_deferred.m_backgroundClearDepthStencilState, 0);
    Draw(4, 0);
    PopDepthStencilState();

    PopDebugEvent();

    // restore any constant buffer pointers we've trashed
    ConstantBufferMapHelper<PerFramePixelConstantBuffer> framePixelCB(m_immediateContext, m_perFramePixelConstantBuffer);
    framePixelCB.SetPixel(VertexConstantBufferID_PerFrame);
}
#endif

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

void Device::ApplyDeferredLighting()
{
#ifdef DEFERRED_LIGHTING
    // accumulate lighting to back buffer
    ApplyLighting();
#endif
}

void Device::Present()
{
    // render anything which should happen after the deferred render (eg. debug things)
    {
        ScopedDebugEvent overlay(this, "Overlay");

        PushDepthStencilState(m_debugDepthStencilState, 0); // debugs render without depth test

        Line::RenderAll();
        Locators::RenderAll();
        Text::RenderAll();
        Sphere::RenderAll();

        PopDepthStencilState();
    }

#ifdef ANTI_ALIAS
    ApplyAntiAliasToBackBuffer();
#endif

    m_swapChain->Present(1, 0);
}

#ifdef ANTI_ALIAS
void Device::CreateAntiAliasResources()
{
    // create a render target compatible with the back buffer
    D3D11_RENDER_TARGET_VIEW_DESC desc;
    m_backBuffer->GetDesc(&desc);

    m_targetLighting = (DX11RenderTargetTexture*)InternalCreateRenderTarget(ResourceName("LightingTarget"), m_width, m_height, desc.Format);

    ShaderCodeSetup vertexSetup(ShaderType_Vertex, "AntiAliasVertex.hlsl", true);
    ShaderCodeSetup pixelSetup(ShaderType_Pixel, "AntiAliasPixel.hlsl", true);
    std::unique_ptr<ShaderCode> vertexShaderCode = std::unique_ptr<ShaderCode>(Compile(vertexSetup));
    std::unique_ptr<ShaderCode> pixelShaderCode = std::unique_ptr<ShaderCode>(Compile(pixelSetup));

    VertexLayoutSetup layoutSetup;
    layoutSetup.Add(VertexLayoutSetup::Semantic_Position, 0, VertexLayoutSetup::Format_Float2);
    layoutSetup.Add(VertexLayoutSetup::Semantic_TexCoord, 0, VertexLayoutSetup::Format_Float2);

    std::unique_ptr<VertexLayout> layout = std::unique_ptr<VertexLayout>(CreateLayout(layoutSetup, vertexShaderCode.get()));
    assert(layout->GetStructSize() == sizeof(FullScreenQuadVertex));

    m_antiAliasVertexShader = CreateVertexShader(vertexShaderCode.get());
    m_antiAliasPixelShader = CreatePixelShader(pixelShaderCode.get());

    m_antiAliasVertexBuffer = CreateVertexBuffer(ResourceName("AAVB"), s_fullScreenQuadVertexBuffer, (UINT)layout->GetStructSize(), FullScreenQuadVertex::Num, layout.get(), true);
    assert(layout->GetStructSize() * FullScreenQuadVertex::Num == sizeof(s_fullScreenQuadVertexBuffer));

    AntiAliasConstantBuffer cb;
    cb.m_pixelSize.x = 1.0f / (float)GetWidth();
    cb.m_pixelSize.y = 1.0f / (float)GetHeight();

    m_antiAliasConstantBuffer = CreateConstantBuffer(ResourceName("AACB"), &cb, sizeof(AntiAliasConstantBuffer), false);

    m_antiAliasEnabled = true;
}

void Device::DestroyAntiAliasResources()
{
    delete m_antiAliasConstantBuffer;
    delete m_antiAliasPixelShader;
    delete m_antiAliasVertexShader;
    delete m_antiAliasVertexBuffer;

    delete m_targetLighting;
}

void Device::ApplyAntiAliasToBackBuffer()
{
    ScopedDebugEvent marker(this, "AntiAlias");

    m_antiAliasEnabled = (GetAsyncKeyState(VK_CONTROL) == 0);

    if (m_antiAliasEnabled)
    {
        // target: back buffer
        ID3D11RenderTargetView* mrt[] =
        {
            m_backBuffer
        };
        InternalSetRenderTargets(sizeof(mrt) / sizeof(mrt[0]), mrt, NULL);

        // HACK (and possibly even a bad choice of sampler): 
        DX11TextureSampler* deviceSampler = (DX11TextureSampler*)m_deferred.m_textureSampler;
        for (unsigned int i = 0; i < 4; i++)
            m_immediateContext->PSSetSamplers((UINT)i, 1, &deviceSampler->m_samplerState);

        // source: lighting colour output, normals
        ID3D11ShaderResourceView* rtv[] =
        {
            m_deferred.m_targetNormal->m_shaderResourceView,
            m_targetLighting->m_shaderResourceView,
        };
        m_immediateContext->PSSetShaderResources(0, sizeof(rtv) / sizeof(rtv[0]), &rtv[0]);

        //
        ConstantBufferMapHelper<PerFramePixelConstantBuffer> framePixelCB(m_immediateContext, m_antiAliasConstantBuffer);
        framePixelCB.SetPixel(VertexConstantBufferID_PerFrame);

        // set shaders, buffer, and draw
        SetVertexShader(m_antiAliasVertexShader);
        SetPixelShader(m_antiAliasPixelShader);
        SetVertexBuffer(m_antiAliasVertexBuffer);

        SetTopology(Device::Topology_TriStrip);
        Draw(4, 0);

        // restore any constant buffer pointers we've trashed
        {
            ConstantBufferMapHelper<PerFramePixelConstantBuffer> framePixelCB(m_immediateContext, m_perFramePixelConstantBuffer);
            framePixelCB.SetPixel(VertexConstantBufferID_PerFrame);
        }
    }
    else
    {
        // simple copy
        ID3D11Resource* srcResource;
        m_targetLighting->m_shaderResourceView->GetResource(&srcResource);

        ID3D11Resource* dstResource;
        m_backBuffer->GetResource(&dstResource);

        m_immediateContext->CopyResource(dstResource, srcResource);

        srcResource->Release();
        dstResource->Release();
    }
}
#endif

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
